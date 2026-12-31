# ZYGOTE COMP

**An original adaptive vocal dynamics processor — VST3, C++20, JUCE.**
Deterministic DSP that treats sibilants, plosive pops, consonant onsets, breaths and pauses
differently from the vowels it levels, brings **strong and weak syllables to one level**, brings
**a voice that moved away from the microphone back to the level of the close voice** (and, since 0.3,
takes part of the room away again), lowers **breaths**, and delivers to a **loudness target** under a
**true-peak ceiling**. Since 0.5 it can **read a take once and then level it knowing every phrase in advance**, and an
**assistant** listens to 15 seconds of the voice and proposes settings it has measured.

![ZYGOTE COMP user interface](docs/images/zygote_comp_ui_v0.5.png)

> **Status: v0.5.0** (smart loudness, READ TAKE, assistant; with the new functions off it sounds like 0.4.1, bit for bit).
> The engine is verified by 179 automated tests, by measurements on labelled
> synthetic vocal material (synthetic voice, first-order room and microphone model) and, for distance
> compensation, on real voices (20 singers, amateur songs, 20 speakers). Since 0.4 it is also **measured
> against the commercial plug-ins installed on the development machine** (seven vocal compressors, two
> level riders, two breath removers, three de-reverb tools, a true-peak limiter): see
> [Measured against commercial plug-ins](#measured-against-commercial-plug-ins-m13). It has **not yet**
> been validated with listening tests. Feedback is welcome.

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

- **New in 0.5**
  - **READ TAKE**: play the take once and every phrase is known in advance. The gains of loudness, target and distance are right
    from the first syllable and move where it is least heard. On 12 real takes the differences between phrases go from 4.6 dB
    (0.4.1) to 0.9 dB.
  - **LOUDNESS**: phrases brought to one loudness, as the ear hears it, by a single gain that moves only when that is worth
    more than being heard. A **noise guard** keeps the background where it was.
  - **Assistant**: press LISTEN, play 15 s of the voice. It tries some twenty settings on the real engine, measures each
    one, and proposes up to three (Natural, Even, Forward) next to your own, all at the same loudness. No neural network.
- **From 0.4**: undo / redo, A/B compare, **DELTA** (hear only what the processing changes),
  **MATCH** (bypass at the processed loudness), an **external side-chain**, a loudness target that closes
  the loop around the true-peak limiter (within 0.2 LU), faster distance compensation in speech, breath
  control that leaves fricatives alone, and AUTO for Syllable and Distance.

- **Cooperating engines**: peak control, vocal leveling, articulation preservation, sibilance
  protection, plosive management, phrase memory, gain coordination, **syllable-synchronous gain** and
  **distance compensation** (0.2), and **breath control**, **room reduction** and a **delivery stage**
  (0.3).
- **Syllable leveling**: one gain per syllable, held over its vowel, so strong syllables come down
  and weak ones come up without being reshaped. A *Target* control chooses where they meet (strong
  down to weak, typical, weak up to strong) and a *Tolerance* keeps natural stress contrast.
- **Distance compensation**: restores the level (and optionally the lost proximity-effect low end)
  of a voice that moved away, while changes of vocal effort — recognised by the darker timbre of a
  softer voice, vowel by vowel — are largely left alone. Since 0.3.1 it also follows the melody, so the
  low, naturally softer notes of a song are not mistaken for a distant voice. On real voices it recovers
  70–86 % of a level drop in trained singing and 84 % in speech, and undoes 0–8 % of a real change of
  effort in singing (speech: see *Known limitations*). *LEARN CLOSE* fixes the reference.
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
- **157 authored factory presets** in 11 categories, plus user presets and favourites.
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
unless vocal effort explains it. The reference is the level this voice would have near the microphone
*at its present pitch*: singers get about 0.75 dB louder per semitone, and the engine learns that slope
online (a regularised recursive regression on the YIN pitch), so a low note is not read as a step back.
The cue for effort is the spectral tilt, the level of the 3–8 kHz band against the K-weighted level: a
softer voice loses about 0.7 dB of it per dB (measured on 20 singers), a talker who moves away none, or
gets brighter on a cardioid. The reference moves down only on evidence sustained over about two
seconds; the gain reacts in a fraction of a second. The
cues are measured inside vowel nuclei; the tilt is cleaned of its band's noise; modulation
depth (room) is a secondary cue only. The gain follows a 0.5 s vowel-nucleus level, leaves deficits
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

## Smart loudness, READ TAKE and the assistant (new in 0.5)

**The question.** A leveler is asked for two opposite things: bring the voice to its place, and do not be heard moving. ZYGOTE COMP
writes both in the same currency. The *loudness* of a moment is measured as the ear has it: K-weighted energy in eight wide
bands, compressed and summed, which is the level a BS.1770 meter reads plus 20 log of *how many bands really sound* (the
entropy of the spectrum). The *price* of moving the gain is how well the movement would be heard at that instant: high inside a
held vowel, close to nothing while the voice attacks or between words. No events, segments or classes: two continuous functions.

**READ TAKE.** The take is measured once while the host plays it (normal speed or an export). Then the gain is the *exact* minimum of
loudness error plus audible movement over the whole take, found by dynamic programming, and one constant brings the whole to
the target through a model of the limiter. Distance compensation reads the same take with averages over whole passages. The
result is tied to the host's timeline, saved with the session, worked out again in a moment when a control changes, and left
as soon as other audio plays there. The mathematics is known (total variation, dynamic programming); we have not found it
applied this way to an audio gain.

**Live** the future is missing, and the level of a phrase that has just begun can only be guessed: within 4 dB after 0.2 s, within
2 dB after 2 s, while the phrase before says almost nothing. The live stage keeps such a guess and its doubt (a Kalman filter)
and lets the gain follow it inside a corridor as wide as a movement would be heard. It does little to the differences between
phrases, and says so; what it brings live is the right level almost at once instead of after many seconds.

Measured on 12 real takes (singing and speech), Studio mode, target −16 LUFS, true peak on, first 45 s:

| | spread of the phrases, dB (median) | first phrase off, dB | integrated loudness, LUFS (median, worst error) | gain moved inside vowels, dB/min | background against the voice, dB |
|---|---|---|---|---|---|
| 0.4.1 (LOUDNESS 0 %) | 4.6 | 8.7 | −16.07, 3.22 LU | 42 | +1.1 |
| LOUDNESS 100 %, live | 2.3 | 4.9 | −15.94, 2.29 LU | 38 | −2.7 |
| READ TAKE, LOUDNESS 0 % | 2.5 | 1.9 | −15.99, 0.17 LU | 0 | +0.8 |
| READ TAKE, LOUDNESS 100 % | **0.9** | **0.5** | −15.99, 0.17 LU | 0 | −1.5 |

Live and without a target, from the fifth second on, that is the effect on the phrases alone: 2.59 → 2.37 dB behind the Studio mode, closer in 12 takes of
12; 1.58 → 1.45 dB behind a firmer compressor, farther apart in none. ([M14 report](Analysis/Reports/M14_REPORT.md))

The spread of phrases is measured with the same loudness formula the law works with, so part of the advantage is in the measure;
no listening test yet.

**The assistant** (page ASSISTANT) keeps 15 s of the voice as it passes and runs the engine itself over it with some twenty settings, on a
few low-priority threads, while the plug-in goes on working. Each run is judged by what it did: how uneven the voice still is, how much
the gain is heard moving by itself, how far the background came up, how dense the result is. A click on a card sets a proposal,
as one undo step and at the loudness you have now, so you compare by ear and not by level; YOURS brings your settings back. It also
says in plain words what it heard: phrases, background, breaths, pops, sibilants, distance, room, clipping. On sixteen
voices it was not made with, measured on the part of each take it had not heard, the loudness wanders by 3.7 dB untouched and by 2.6, 2.1 and 1.8 dB
with Natural, Even and Forward. Under its own judges Natural and Forward do better than the rules of AUTO (cost 12.5 against 14.2 and 17.5 against
18.3) and Even as well (9.0 both). Fitting the amount to the voice, instead of using the same for everybody, gains little on average: 15 s are not
much to go by. The judges are a design choice, so this says that what it finds holds beyond what it heard, not that it sounds better.

![The assistant](docs/images/zygote_comp_assistant_v0.5.png)

## Measured against commercial plug-ins (M13)

*Measured with 0.4.0; not repeated with 0.5.*

`Tools/BenchHost` renders the same files through every installed VST3 plug-in without a user interface
(latency removed, settings read back at the end of each render: one product rewrites its own settings
after about 6 s and is given a 10 s pre-roll). Each product is calibrated to do **the same work** as ZYGOTE
COMP (bisection on its main control), then the side effects are compared. Synthetic labelled voices for
compression, breath and room; real voices for distance. Product names are withheld here (licence terms);
the full report stays on the measuring machine. No listening tests: these are measurements.

| Test | ZYGOTE COMP | the commercial products |
|---|---|---|
| Compression at equal evenness of level: phrase range (dB, lower is better) | **2.8** | 3.2–3.8 (7 compressors) |
| Breaths / pauses raised by the release (dB, lower is better) | **3.8 / 4.1** | 4.7–6.7 / 4.9–7.9 |
| THD+N at −18 dBFS (settled tone) | −141 dB | −148 dB (two products, **cleaner**), −50 to −89 dB (five) |
| Syllable spread after compression (dB, lower is better) | 1.62 | **1.49**–1.58 |
| CPU in the same run (0.4.0; 0.4.1 needs 16 % less, the comparison was not repeated) | **the highest** | lower, most of them several times |
| Real changes of vocal effort undone by distance/level riding (lower is better) | **7–41 %** | 60–83 % (compressors and two riders) |
| Level drops recovered (real voices) | **69–87 %** | 52–78 % |
| Breath reduction at equal depth: side effects on vowels, consonants, sibilants | within 0.1 dB, **zero latency** | best dedicated tool equal, 200 ms latency; an AI tool did not detect the synthetic breaths |
| Room: reverberant tail removed / closeness to the direct sound | 3–10 dB, slightly farther | AI tools: 13–30 dB and closer (**better**) |
| Loudness target, error at −14 / −16 LUFS with −1 dBTP | within 0.16 LU, zero latency | reference limiter set by hand: exact, 3115 samples of latency |

Not measurable: the plug-ins of one vendor hang while loading without a user interface.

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
spectral tilt of lower effort, either at the same pitch or with the pitch lowered
by 0.25 semitones per dB (speech; a deliberately conservative half of the slope reported in the
literature). *Effort leak* = fraction of a deliberate effort drop that is undone.

| Processor | Close − far level, 40 cm (in 15.6 dB) | 25 cm (in 13.1 dB) | 80 cm (in 19.3 dB) | Effort leak −5 / −8 / −12 dB, tilt only ↓ | … with the pitch change ↓ |
|---|---|---|---|---|---|
| **AVDA distance, Effort Guard 75 %** | **2.6 dB** | **0.8 dB** | 5.7 dB | **0 / 26 / 0 %** | **0 / 1 / 0 %** |
| AVDA distance, Effort Guard 100 % | 2.6 dB | 0.8 dB | 5.7 dB | 0 / 15 / 0 % | 0 / 0 / 0 % |
| AVDA distance, Effort Guard 0 % | 2.6 dB | 0.8 dB | 5.7 dB | 94 / 92 / 87 % | 91 / 79 / 78 % |
| Slow RMS compressor (50/1000 ms, 4:1), same average correction | 4.7 dB | 4.1 dB | 5.4 dB | 67 / 69 / 70 % | 69 / 71 / 71 % |
| *v0.3.1, Effort Guard 75 %* | *3.1 dB* | *1.3 dB* | *6.5 dB* | *0 / 25 / 0 %* | *0 / 1 / 0 %* |
| *v0.3.0, Effort Guard 75 %* | *3.3 dB* | *1.9 dB* | *7.2 dB* | *3 / 10 / 3 %* | *5 / 4 / 3 %* |
| *v0.2.1, Effort Guard 75 %* | *3.3 dB* | *1.7 dB* | *7.2 dB* | *15 / 7 / 15 %* | *23 / 4 / 7 %* |

With an omnidirectional microphone (no proximity effect) the residuals at 40 / 80 / 25 cm are
1.3 / 3.5 / 1.5 dB (v0.3.1: 1.5 / 4.0 / 2.1 dB). The lower residuals of 0.4.0 come from the 0.5 s
response of the speech modes. The 26 % at −8 dB is one passage of the synthetic voice:
above 3 kHz that voice is 10–19 dB darker than the typical real voice of our three corpora, and when it
gets softer the band sinks into the room noise, where the engine cannot read the timbre.

What this shows, honestly: the syllable engine evens syllables with far smaller side effects than
compressors at the same evenness (it does not lift pauses and changes the consonant/vowel balance
much less); at zero latency it deforms the start of a syllable more than with lookahead. The distance
engine recovers ~12.5 dB of a 15.6 dB drop and keeps most of a deliberate effort change, while a slow
compressor flattens effort and
distance alike. At 80 cm the noise margin limits the correction by design, and in the pauses of
distant passages the room noise rises by the gain applied (about 12 dB here): limit *Max Gain* if that
matters, or reduce the room tail with *Room*. Full tables, ablations and limitations:
[Analysis/Reports/M10_REPORT.md](Analysis/Reports/M10_REPORT.md).

### Distance on real voices (M12)

Close voice for 15–30 s, then one single change; mean distance gain on the vowels from 2 s after it,
as a fraction of the level drop (median over the speakers; Distance 100 %, Effort Guard 75 %). Singing and
songs: VocalSet (20 singers) and vocadito (amateur songs); speech: PTDB-TUG (20 speakers). Half of the
speakers chose the engine's constants, the other half checked them: both halves are in the report.

| Recovered (higher is better) | 0.3.0 | 0.3.1 | **0.4.0** |
|---|---|---|---|
| Long sung notes, level drop only (median 10 dB) | 34 % | 70 % | **70 %** |
| Slow scales / arpeggios, −10 dB | 42 / 53 % | 77 / 75 % | **77 / 75 %** |
| Songs with lyrics, −10 / −6 dB | 71 / 53 % | 84 / 56 % | **84 / 56 %** |
| Amateur songs, −10 dB | 37 % | 56 % | **56 %** |
| Speech, −10 / −6 dB | 58 / 7 % | 74 / 35 % | **84 / 40 %** |
| Songs moved from 8 to 40 cm in a room (model), cardioid / omni | 58 / 57 % | 63 / 71 % | **63 / 71 %** |
| Speech moved from 8 to 40 cm in a room (model), cardioid / omni | 63 / 66 % | 67 / 75 % | **72 / 82 %** |

| Real change of effort undone (lower is better) | 0.3.0 | 0.3.1 | **0.4.0** |
|---|---|---|---|
| Long notes, forte → pianissimo | 3 % | 0 % | **0 %** |
| Slow scales / arpeggios, forte → piano | 38 / 4 % | 8 / 1 % | **8 / 1 %** |
| Speech, −10 dB with 0.5 / 0.3 dB of tilt per dB (simulated) | 4 / 5 % | 0 / 4 % | **0 / 5 %** |

Singing is unchanged in 0.4.0; speech recovers faster (Distance Response 0.5 s in the speech modes):
half of a −10 dB drop after about 3.5 s instead of 4, 87 % after 8 s instead of 73 %. False gain on the
close voice is unchanged (songs 0.3 dB). The recordings themselves are not part of this repository.
Full tables: [Analysis/Reports/M12_REPORT.md](Analysis/Reports/M12_REPORT.md).

### Breath, room and delivery (M11, labelled synthetic material)

| Measurement | Result |
|---|---|
| Breaths, Breath 12 dB (zero latency / 40 ms lookahead) | −6.7 / −7.9 dB male speech, −8.1 / −9.9 dB female speech, −9.0 / −10.2 dB singing (unchanged in 0.4.0) |
| Long word-medial fricatives (/f/, /h/, 150–350 ms), Breath 12 dB | 0.0 dB (0.3.1: −0.5 to −1.0 dB) |
| Breaths, Breath 20 dB (zero latency / 40 ms lookahead) | −9.2 / −11.2 dB, −11.2 / −15.4 dB, −13.9 / −16.6 dB |
| Vowels, phrase endings, sibilants, aspiration, stop bursts | within 0.1 dB at every setting |
| Room tail after phrases, Room 100 % (talker at 8 / 40 / 80 cm from a cardioid, T60 0.45 s) | −9.5 / −5.6 / −3.2 dB (at 80 cm the tail sits near the room noise, which is left alone) |
| Vowels with Room 100 % | −0.3 to −0.6 dB (the model's small attenuation of steady sound) |
| Room in synthetic rooms, DRR 0 dB, T60 0.3 / 0.6 / 1.0 s (unit tests) | tails −7.5 / −10.1 / −9.9 dB, voice −0.3 / −1.3 / −2.4 dB, T60 estimate within 10 % |
| Loudness target −23 / −16 / −14 LUFS (Broadcast, true peak −1 dBTP; independent BS.1770 measurement) | −22.97…−22.98 / −15.85…−15.95 / −13.80…−14.05 LUFS (0.3.1: −16.10…−16.37 / −14.49…−15.06) |
| True peak with TRUE PEAK on (independent 4x reference) | −1.00 dBTP in every case |

Since 0.4.0 the target closes the loop around the true-peak limiter: the loudness the limiter takes
away is measured and given back, so −14 and −16 LUFS are met within 0.20 LU even when the limiter has
to work hard (up to 7.7–9.5 dB of limiting on the loudest material). Full tables:
[Analysis/Reports/M11_REPORT.md](Analysis/Reports/M11_REPORT.md).

### Vocal events (M3, re-measured with v0.2.0: unchanged within 0.01 dB; with v0.2.1, v0.3.0, v0.3.1 and v0.4.0: identical, 3024 of 3024 values)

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

1. Download `ZYGOTE-COMP-v0.5.0-windows-x64-VST3.zip` from
   [Releases](https://github.com/ZygoteCode/ZYGOTE-COMP/releases).
2. Extract it and copy the whole **`ZYGOTE COMP.vst3`** folder to
   `C:\Program Files\Common Files\VST3\` (administrator rights required).
3. Rescan plug-ins in your host. The plug-in appears as **ZYGOTE COMP** by **ZygoteCode**
   (category *Fx | Dynamics*).

Requirements: Windows 10/11 64-bit and a VST3 host. The binary uses the static MSVC runtime, so no
redistributable is needed. It is not code-signed yet. A standalone application is also provided.
Sessions and presets saved with 0.1 open in 0.2 and sound exactly as before (every new engine
starts off). Sessions and presets from 0.2 open in 0.3 with Breath, Room
Reduction, the loudness target and TRUE PEAK off. A distance reference learned with an older version
keeps its level; its timbre is measured differently since 0.3.1 and is learned again from the close
voice. Sessions from 0.3 open in 0.4 with the new monitoring switches off, the external key off and A
and B equal; with AUTO on they keep the 0.3 AUTO behaviour. The speech modes and speech presets now
start from a 0.5 s Distance Response; saved sessions keep their own value. Sessions from 0.4 open in 0.5 with LOUDNESS at 0 %
and no take read: they sound as they did, bit for bit.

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

**The short way (0.5):** page **ASSISTANT**, press **LISTEN**, play the voice, click one of the proposals. Then page **TAKE**, press
**READ TAKE** and play the take once from start to end.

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
| **Loudness** (0.5) | share of every loudness difference between phrases that is taken away; 0 % is off |
| **READ TAKE** / CLEAR / USE TAKE (0.5) | read the take once while the host plays it; forget it; use its gains or work live (TAKE page) |
| **LISTEN** and the cards YOURS, NATURAL, EVEN, FORWARD (0.5) | the assistant (ASSISTANT page) |
| **Noise Guard** (0.5) | with LOUDNESS on, takes back in the pauses the gain that would lift the background (DELIVERY page) |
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
| **UNDO / REDO** | undo and redo of your edits (Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y): one step per action (a knob gesture, a preset, a mode switch, an A/B switch); host automation and AUTO are not recorded |
| **A / B / A>B** | two complete settings to compare, copy one to the other; both saved with the session (lookahead, true peak, external key and monitoring are shared) |
| **DELTA** | listen to what the processing changes: processed minus original (at matched loudness with MATCH) |
| **MATCH** | loudness-matched bypass: BYPASS plays the original at the loudness of the processed signal |
| **EXT KEY** | external side-chain for the leveler and the peak control (optional mono or stereo side-chain input); the other engines follow the voice |

## AUTO mode

AUTO analyses only active voice — level distribution, dynamic range, phrase-to-phrase variation,
sibilance, pops, low-frequency balance and noise floor — and, once enough voice has been heard
(≈10 s), adjusts threshold, ratio, de-essing, pop protection, lift and sidechain HPF with hysteresis.
A control you move yourself is never touched again by AUTO; **Apply Recommended** applies everything
at once and clears those overrides. AUTO never tries to infer gender, identity, emotion or words.
Since 0.4 it also sets **Syllable** (more leveling when the syllables vary by more than 3 dB) and
**Distance** (on when more than 5 % of the voice reads as a distant voice); a session saved with AUTO on
by an older version keeps the older behaviour until AUTO is switched on again.

## Presets

157 factory presets in eleven categories: Spoken Voice, Singing, Microphone and Recording, Dynamic
Problems, Creative Processing, Broadcast and Loudness, Mode Starters, Utility, **Syllable and
Distance** (Even Syllables, Strong Syllables Down, Weak Syllables Up, Distance Rescue, Moving
Presenter, Lean-Back Podcast Guest, ...) and, new in 0.3, **Delivery and Room** (Podcast Delivery −16
LUFS, Podcast Mono File −19 LUFS, Streaming Voice −14 LUFS, Broadcast R128 −23 LUFS, Breath Tamer,
Audiobook Breath Control, Singer Breath Softener, Roomy Interview Rescue, Lecture Hall Voice, Home
Office Call) and, new in 0.5, **Smart Loudness and Take** (Read Take Lead Vocal, Read Take Narration, Read Take Podcast −16 LUFS,
Phrase Rider, Quiet Background Leveler, ...); the 149 older presets are unchanged. In 0.2 every existing preset received an explicit setting for the two 0.2 engines (on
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
| Channels | mono → mono, stereo → stereo (linked gain); optional mono or stereo side-chain input (EXT KEY) |
| Sample rates | 44.1, 48, 88.2, 96, 176.4, 192 kHz |
| Parameters | 50 (state version 5; older sessions are migrated) |
| CPU (worst case: every engine and stage, 20 ms lookahead, stereo, one core of the development machine) | ~6.2–7.2 % at 44.1/48 kHz, ~11–13 % at 96 kHz, ~19–23 % at 192 kHz ([PERF_v0.3.1](Analysis/Reports/PERF_v0.3.1.md)); 0.4.0 the same within the noise of interleaved runs ([PERF_v0.4.0](Analysis/Reports/PERF_v0.4.0.md)); 0.4.1 with the default settings −16 % (3550 → 2980 processor cycles per stereo sample at 48 kHz); 0.5.0 not measured (LOUDNESS adds an FFT of 1024 points every 10 ms while it is on); room reduction and true peak cost only while on |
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

- **179 automated tests** (Catch2): DSP primitives against analytic responses, baselines, AVDA
  invariants (bit-exact transparency at Amount 0, zero allocations, block-size invariance,
  stability on silence/DC/square waves/NaN), syllable equalisation, distance versus effort, pitch
  and formant tracking, breath control, room reduction and reverberation-time estimation, BS.1770
  meter (EBU Tech 3341 / 3342), true-peak limiter against a 32x reference, loudness target, noise
  margins, lookahead latency and exact delays, session migration, plug-in integration, preset
  regression, AUTO, smart loudness (the whole-take law against brute force), read takes on a host timeline, the assistant, and **hosting of the built VST3** through JUCE's VST3 host implementation.
- **Python measurement harness** driving the production DSP through the offline renderer
  `zygote_render`:

```powershell
uv venv .venv --python 3.11; uv pip install --python .venv\Scripts\python.exe numpy scipy matplotlib
.venv\Scripts\python.exe Analysis\Python\run_m2_baselines.py            # static curves, time constants
.venv\Scripts\python.exe Analysis\Python\run_m3_comparison.py           # AVDA vs baselines, ablation
.venv\Scripts\python.exe Analysis\Python\run_m10_syllable_distance.py   # syllables, distance, effort
.venv\Scripts\python.exe Analysis\Python\run_m11_v03.py                 # breath, room, delivery loudness
.venv\Scripts\python.exe Analysis\Python\run_m12_real_voices.py         # distance on real voices
.venv\Scripts\python.exe Analysis\Python\run_m14_loudness.py            # smart loudness, READ TAKE, assistant
```

- Real-voice studies (`run_m12_real_voices.py`, `run_m14_loudness.py`, `run_vocalset_effort.py`, `run_vocalset_guard.py`) read
  local copies of VocalSet and vocadito (CC BY 4.0), PTDB-TUG (ODbL 1.0), the songs of Dai, Mauch and Dixon (2015) and AVID (CC BY 4.0),
  which are never committed.

- Tools: `zygote_perf` (CPU cost), `zygote_ui_snapshot` (renders the editor to PNG without a host), `zygote_assistant_exam` (what the
  assistant chooses on 15 s of a voice, judged on the rest).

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

- Smart loudness is measured on real voices but not yet heard by listeners. Live, it changes the differences between phrases only a
  little (the level of a phrase is known after it has been heard): READ TAKE is the function for that. READ TAKE needs a host that
  reports its timeline, and reads at playback speed.
- The assistant judges with four measures whose weights are a design choice, not the result of listening tests. It knows no
  style and does not hear timbre or the rest of the mix, and 15 s are not a whole song.
- Except for distance compensation, everything is tuned and measured on synthetic material; listening
  tests are pending. The real-voice measurements of distance use simulated distances and, for speech,
  simulated effort. A first check on five real talkers who read normally and then softly suggests that
  speech which gets softer on purpose is often raised as if the talker had moved away (three of the five):
  for such material lower *Distance*. The measurement on more talkers is still to be done.
- Without lookahead the first instants of a transient faster than the attack can exceed Peak
  Ceiling, and the gain of a weak syllable arrives after the start of the syllable.
- Syllable leveling follows vowel nuclei, not words: very fast, fused syllables are grouped; in
  singing use Sensitivity 6 dB or vibrato splits long notes.
- Distance compensation alone does not remove room reverberation (Room Reduction lowers the tail,
  with LOOKAHEAD 20 ms or more, but cannot make a far voice dry); in noisy rooms the noise margin
  limits the correction of very distant voices and the room noise in distant passages rises with the
  gain. Timbre is the only cue for effort: a singer or talker who gets softer without getting darker is
  treated as distant and a darker and softer register as effort (narrow-band calls keep the cue in the
  3–4 kHz band: measured). Distance changes that cost less than about 5 dB are left to the leveler.
- Two talkers on one microphone: when one moves away, the other receives part of the gain meant for
  the first (0.5–3.5 dB measured). A per-talker reference based on pitch was tried and left out.
- Pops whose energy lies almost entirely above 60 Hz are detected less reliably (real pops behind an
  80–100 Hz low-cut are found 87–95 % of the time).
- Breath: a breath with a whistle as loud as its noise is lowered about half as much as a plain one.
- Room reduction removes less reverberation than the AI de-reverb tools measured in M13 and moves the
  sound slightly away from the direct sound.
- **CPU**: in the comparison with commercial plug-ins (same machine, same material) ZYGOTE COMP was the
  heaviest. 0.4.1 needs 16 % less with the default settings; the comparison was not repeated. Most of the
  analysis runs sample by sample even for engines that are switched off.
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

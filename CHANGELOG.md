# Changelog

All notable changes to ZYGOTE COMP are documented here. Versions follow
[Semantic Versioning](https://semver.org/); while the major version is 0 the software is in initial
development and parameters or presets may still change.

## [0.5.1] — 2026-12-31

### Fixed
- The assistant no longer slows to a crawl on a busy computer. Its trials ran at a low priority, which Windows can leave
  without any time for tens of seconds while other programs keep every core busy (53 s instead of 5 s in one test). They now
  run at normal priority, on at most three threads; the audio threads of the host stand far above them.

The sound is that of 0.5.0.

## [0.5.0] — 2026-12-31

The voice known in advance: a take that is read once, phrases at one loudness, and an assistant that tries settings on the
real engine and measures them. With the new functions off the sound is that of 0.4.1, bit for bit.

### Added
- **READ TAKE** (page TAKE). Play the take once: from then on the gains of LOUDNESS, of the loudness target and of DISTANCE are worked
  out over the whole take, right from the first syllable. The gain is the exact minimum of loudness error plus audible movement.
  Read on the host's timeline, drawn on the page, saved with the session (compressed), worked out again when a control changes,
  read again only where it is played again, left as soon as other audio plays there. USE TAKE compares it with live work.
- **LOUDNESS** (main row): brings the phrases to one loudness as the ear hears it (energy times spectral diversity, eight wide bands).
  One gain for phrases and target; it moves only when that is worth more than being heard. The percentage is the share of every
  difference that is taken away. Off by default.
- **NOISE GUARD** (page DELIVERY): with LOUDNESS on, takes back in the pauses the gain that would lift the background.
- **Assistant** (page ASSISTANT): LISTEN keeps 15 s of the voice, some twenty settings are run through the real engine in the
  background, and up to three proposals (NATURAL, EVEN, FORWARD) appear next to YOURS with what each one measured. One click sets one,
  at the present loudness, as one undo step. It also says what it heard. No neural network, nothing leaves the computer.
- **Eight presets** in a new category, *Smart Loudness and Take* (157 in all). The 149 older ones are unchanged.
- `zygote_render`: `--take` renders with the gains of the take read first, `--read key=value`, `--timeline`.

### Changed
- With LOUDNESS above 0 % the loudness target is reached at the first words instead of after many seconds; the gain at rest is
  remembered with the session, so the next playback starts from it.
- The page tabs are narrower (six pages); the dynamics view also draws the loudness gain.

### Notes
- Live, LOUDNESS changes the differences between phrases only a little: nobody knows how loud a phrase will be before hearing
  it. READ TAKE is the function for that. An earlier live version, never released, made voices behind a compressor less even
  and was replaced (DSP_MATHEMATICS 18.6).
- CPU was not measured for this version. No listening tests yet.

## [0.4.1] — 2026-12-30

The same sound as 0.4.0 with less CPU.

### Changed
- **16 % less CPU with the default settings**: 3550 → 2980 processor cycles per stereo sample at 48 kHz
  (Studio mode, a new instance as it opens). Three savings that cannot change a result:
  - the true-peak meter skips its interpolation when no value its window can produce can exceed the maximum
    already read (exact bound: L1 norm of the interpolator × window maximum);
  - Breath Control does not run at 0 dB, once its last reduction is released;
  - the measurement of the loudness target does not run while the target is off and its gain is back at 0 dB.

  The output is bit-identical to 0.4.0 on 12 combinations of material and settings, one of them with every
  engine and stage on. Parameters, presets and sessions are unchanged.
- `zygote_perf --defaults` measures a new instance as it opens, and every run also reports processor cycles
  per stereo sample, which do not depend on what else the machine is doing.
- `scripts/build.ps1 -Jobs N` limits the parallel compile jobs on a machine in use.

### Documentation
- Known limitation made explicit: in a first check on five real talkers a voice that gets softer on purpose
  was often raised as if it had moved away. The earlier figures for speech use simulated effort.
- `docs/NEURAL_STUDY.md` (Italian): a study on paper of where neural networks would make sense. Nothing of it
  is implemented: the plug-in contains no neural network.

## [0.4.0] — 2026-12-22

Measured for the first time against real commercial plug-ins; undo, A/B and honest comparisons inside the
plug-in; closed-loop delivery; fixes found by the measurements.

### Added
- **Undo / redo** (UNDO, REDO; Ctrl+Z, Ctrl+Shift+Z or Ctrl+Y). One step per action: a knob gesture, a
  button, a preset, a mode switch with its settings, APPLY RECOMMENDED, an A/B switch. Host automation and
  the continuous AUTO adaptation are not recorded.
- **A/B compare** (A, B, A>B / B>A). Each slot keeps a complete set of the sound controls; lookahead, true
  peak, the external key and the monitoring switches are shared. Both slots are saved with the session.
- **DELTA**: listen to what the processing changes (processed minus original; at matched loudness when
  MATCH is on).
- **MATCH**: loudness-matched bypass. BYPASS plays the original at the loudness of the processed signal
  (K-weighted, measured on the voice over 3 s), so a comparison is about sound, not level.
- **External side-chain (EXT KEY)**: an optional mono or stereo side-chain input keys the leveler and the
  peak control; the syllable, distance, breath, de-ess and plosive engines keep following the voice. Without
  a side-chain signal the plug-in keeps using its own input and the switch reads "KEY: NONE".
- **AUTO adapts Syllable and Distance** too: more syllable leveling for a voice whose syllables vary more
  than 3 dB, Distance on when more than 5 % of the voice reads as a distant voice. Sessions saved before
  0.4.0 with AUTO on keep the previous AUTO behaviour until AUTO is switched on again.
- `Tools/BenchHost` (`zygote_bench_host`): renders audio through any installed VST3 plug-in without a user
  interface (pre-roll, real-time pacing, latency compensation, parameter read-back at the end of a render).
  `run_m13_competitors.py` and `m13_report.py` compare ZYGOTE COMP with the installed products at equal
  work; reports that name products stay on the measuring machine (`Analysis/Reports/private/`, not in git).
- Measurement options: telephone band and noisy room for M12; long fricatives, whistled breaths and low-cut
  pops in the synthetic corpus (defaults unchanged).

### Changed
- **Closed-loop loudness target.** The target gain now gives back the loudness the true-peak limiter takes
  away, measured on short windows at the limiter's input and output. Worst error at −14 / −16 LUFS: 1.06 LU
  → 0.20 LU. The limiter works harder (peak reduction 5.2 → 7.7 dB on loud speech), as the target requires.
  −23 LUFS and every setting without the limiter or the target are unchanged.
- **Faster distance compensation in speech.** Distance Response is 0.5 s (was 1 s) in the speech modes
  (Natural, Studio, Intimate, Broadcast, Transparent) and in the 45 speech presets that used the default.
  On the 20 PTDB-TUG talkers: +10 points of a 10 dB drop recovered, +5 / +7 points of a cardioid / omni
  move, vocal-effort changes left alone as before (0 % and 5 % undone), on both halves of the talkers.
  Singing and Power Vocal keep 1 s; saved sessions keep their value.
- **Breath control leaves fricatives alone.** A noise that starts with no pause after a vowel (a long /f/ or
  /h/ inside a word) is no longer treated as a breath. On real speech the share of voice frames lowered by
  more than 1 dB at Breath 12 dB drops from 9.7–15.7 % to 0.2–1.6 %; breaths are lowered as before.
- Header: UNDO / REDO, A/B and DELTA / MATCH / BYPASS; AUTO GAIN moved next to AUTO; EXT KEY next to
  LOOKAHEAD. Saved-state version 4.

### Measured against commercial products (M13; product names withheld here)
Seven commercial vocal compressors (two analogue emulations, a modern digital compressor in two versions,
an adaptive compressor, a channel-strip compressor), two automatic level riders, two breath removers, three
de-reverb tools and a true-peak limiter, all installed on the development machine, rendered headless on the
same material. Equal-work calibration, then side effects. Synthetic labelled voices for compression, breath
and room; real voices (VocalSet, PTDB-TUG) for distance.
- **Compression, at the same evenness of level:** the most even phrases (phrase range 2.8 dB against
  3.2–3.8), breaths and pauses raised the least (3.8 / 4.1 dB against 4.7–6.7 / 4.9–7.9), zero latency.
  Not the best: distortion (THD+N −141 dB; two products reach −148 dB, the other five −50 to −89 dB),
  syllable spread (1.62 dB against 1.49–1.58) and **CPU, the highest of all** (several times the others in
  the same run).
- **Distance and effort:** every compressor and rider undid real changes of vocal effort as much as level
  drops (60–83 % undone); ZYGOTE COMP undid 7 % (long notes), 41 % (scales) and 21 % (speech) while
  recovering 69–87 % of the level drops.
- **Breath:** the same breath reduction as the best dedicated breath remover with the same small side
  effects, at zero latency instead of 200 ms. One AI-based breath tool did not react to the synthetic
  breaths at all: that row is not meaningful.
- **Room:** behind the AI de-reverb tools. ZYGOTE COMP removes 3–10 dB of the reverberant tail and moves
  the sound slightly away from the direct sound (cepstral distance +0.06 to +0.27 dB); the best tools remove
  13–30 dB and come closer to it.
- **Delivery:** within 0.16 LU of the target at zero latency; the reference limiter, with its gain set
  by hand to the target, is exact but adds 3115 samples of latency.
- THD+N in this comparison is measured on a settled tone (the last 2 s of 6 s): a first version read the
  same build at −141 or −105 dB depending on when its settings arrived, and favoured ZYGOTE COMP.
- Not measurable headless: the plug-ins of one vendor (they hang while loading without a user interface).
  No listening tests: these are measurements, not perceptual judgements.

### Investigated, not adopted
- A second pop-detection band above 60 Hz: no gain on the synthetic worst case, new false alarms on a low
  male singer; real low voices overlap the features of such pops.
- An AVX2 build: 1–3 % faster on this code, not worth a second binary.
- A second effort cue (1–3 kHz tilt) for band-limited audio: no measurable effect (narrowband calls keep the
  cue in 3–4 kHz; in noisy rooms the noise margin decides).
- One distance reference per talker for several voices on one microphone: pitch alone does not tell the
  talkers apart reliably (good for one man and one woman, wrong for two similar voices). Left for a
  timbre-based version.

### Known limitations
- A strongly whistled breath is lowered about half as much as a plain one.
- A voice that sings softer without a darker timbre is still treated like a voice that moved away.
- With two talkers on one microphone, the one who did not move receives some gain meant for the other.

## [0.3.1] — 2026-12-21

Distance compensation tuned and checked on real voices.

### Changed
- **Distance follows the melody.** The level of a singing voice rises by about 0.75 dB per semitone; the
  engine learns that slope online and compares the voice with the level it would have near the
  microphone *at its present pitch*. The low, softer notes of a song are no longer read as a distant voice
  (false gain on close singing: 1.3 → 0.3 dB in songs, 0.8 → 0.2 dB in scales).
- **One darker note no longer moves the close reference.** The reference follows a softer voice only on
  evidence sustained over about two seconds. In 0.3.0 a second or two of false effort evidence lowered it
  for good, which is why a pure level drop on long sung notes was compensated by only a third.
- **Steadier timbre cue.** The tilt is now the 3–8 kHz band (fourth-order high-pass) against the K-weighted
  level; the old 3 kHz high-pass let the body of dark vowels through and hid a third of the change. Vowels
  first heard in a softer passage keep their evidence.
- **Effort Guard** at its default (75 %) now protects a clear change of effort completely; it used to let a
  quarter of the gain through.
- **The same behaviour in every mode**, speech and singing. The pitch cue of 0.2.1 (a lower voice counted as
  lower effort in the speech modes) is gone: on real voices it mistook intonation and melody for effort.
- **Breath** works a little deeper with the steadier vowel reference (12 dB: breaths −6.7…−9.0 dB at zero
  latency, −5.9…−7.7 before), with the voice still untouched within 0.1 dB.
- Noise floors ignore periodic sound: legato singing without a pause no longer switches the distance gain
  off, and a take that starts on the voice reads its timbre correctly at once.
- Sessions that use Distance sound different from 0.3.0. A distance reference learned with an older version
  keeps its level; its timbre is learned again from the close voice.

### Added
- M12 report and `run_m12_real_voices.py`: 386 cases from VocalSet, vocadito and PTDB-TUG (local copies, not
  part of the repository), with half of the speakers kept out of the tuning.
- `zygote_render --telemetry-every N` writes one telemetry row every N samples (much faster measurements).
- 8 engine-level tests of the distance decisions (134 tests in total); the cases of each cause fail on 0.3.0.

### Measured
- 20 singers, long notes (`run_vocalset_guard.py`): level-only drop compensated 71 % in the Singing mode
  (0.3.0: 37 %) and 72 % in Studio (27 %); real forte → pianissimo changes undone 0 % in both (4 and 3 %).
- M12, medians: songs −10 dB 84 % (71 %), amateur songs 56 % (37 %), speech −10 dB 74 % (58 %), speech moved
  to 40 cm in a modelled room 67–75 % (63–66 %); effort undone 0–8 % (2–38 %).
- M10 (synthetic): cardioid residuals 3.1 / 1.3 / 6.5 dB at 40 / 25 / 80 cm (3.3 / 1.9 / 7.2); effort leak
  0 / 1 / 0 % with the pitch of speech (5 / 4 / 3 %) and 0 / 25 / 0 % with tilt only (3 / 10 / 3 %): the −8 dB
  passage got worse, because the synthetic voice is so dark above 3 kHz that it sinks into the room noise.

### Known limitations
- Timbre is the only cue for effort: a voice that gets softer without getting darker is treated as distant,
  and on narrow-band audio or when noise covers the voice above 3 kHz the guard cannot see effort.
- In speech half of a level drop takes about 4 s to recover (lower *Response* for a talker who keeps moving).

## [0.3.0] — 2026-12-21

Breath control, room reduction, delivery loudness and faster effort recognition.

### Added
- **Breath** (0 to −20 dB): lowers audible breaths and leaves the voice alone. Breaths are recognised
  relative to the talker — well below the vowels, above the room noise, without pitch, not a sibilant
  or a pop, not attached to a vowel, longer than a consonant and shorter than a whispered passage — and
  attenuated after the leveler, through the lookahead hold like every other reduction.
- **Room Reduction** (DISTANCE page): lowers the late reverberation that makes a distant voice sound far
  away. Statistical late-reverberation model (Lebart, Boucher & Denbigh 2001) in an STFT that runs inside
  the lookahead (needs LOOKAHEAD 20 ms or more, adds no latency of its own), with a blind, deterministic
  reverberation-time estimate (shown on the page) that also reads the room correctly with a close talker.
- **Delivery** (new DELIVERY page): ITU-R BS.1770-4 / EBU R128 meter (momentary, short-term,
  integrated, loudness range, true-peak maximum, reset), **Loudness Target** (−23 / −19 / −16 / −14 LUFS,
  slow gated gain that holds in pauses) and an oversampled **True Peak** limiter with an adjustable
  ceiling (default −1 dBTP, about 2.3 ms of latency reported to the host).
- **10 factory presets** in the new *Delivery and Room* category (149 in total). Presets never switch
  TRUE PEAK, which changes latency (like LOOKAHEAD).
- Telemetry columns for the new stages; `zygote_ui_snapshot` can render the DELIVERY page.
- New measurements: M11 report (breath, room, delivery) with an independent BS.1770 implementation,
  real-voice studies on VocalSet (CC BY 4.0, local copy only).
- 45 new automated tests (126 in total), including EBU Tech 3341 / 3342 meter cases, true-peak limiter
  checks against a 32x reference, FFT, reverberation-time estimate and suppression, formant tracker and
  processor-level breath, room and delivery tests.

### Changed
- **Faster effort recognition**: the distance engine compares each vowel's spectral tilt with the
  talker's own typical tilt for that vowel (a linear-prediction formant tracker labels the vowels), so
  its slow cues average 0.8 s of vowels instead of 2 s.
- 44 parameters (5 new, all off by default); state version 3. Sessions and presets from 0.1 and 0.2
  open with every new stage off and sound as saved.

### Measured (synthetic labelled material unless noted)
- Effort leak of the distance engine (fraction of a deliberate effort drop undone, −5 / −8 / −12 dB,
  Effort Guard 75 %): 3 / 10 / 3 % on the tilt-only corpus (0.2.1: 15 / 7 / 15 %), 5 / 4 / 3 % with the
  pitch change of speech (0.2.1: 23 / 4 / 7 %). Distance residuals unchanged on the cardioid (3.3 / 1.9 /
  7.2 dB at 40 / 25 / 80 cm), better with an omni (1.4 / 4.6 / 1.8 dB, was 1.5 / 4.5 / 3.5).
- Real singers (VocalSet, 20 singers, Singing mode): a real pp/forte effort change keeps 96 % of its
  drop (4 % undone); the same notes simply attenuated (a level drop without timbre change) are
  compensated by 37 % — with long single-vowel notes the guard errs towards effort.
- Breath 12 dB: breaths −5.9…−7.7 dB at zero latency, −7.0…−9.6 dB with 40 ms lookahead (20 dB: −7.9…−11.8
  and −9.4…−14.7 dB); vowels, phrase endings, sibilants, aspiration and stop bursts within 0.1 dB.
- Room Reduction 100 %: room tail after phrases −9.5 / −5.6 / −3.2 dB with the talker at 8 / 40 / 80 cm
  (at 80 cm the tail sits near the room noise, which is left alone); vowels −0.3…−0.6 dB; synthetic rooms
  (DRR 0 dB, T60 0.3 / 0.6 / 1.0 s): tails −7.5 / −10.1 / −9.9 dB, voice −0.3 / −1.3 / −2.4 dB; T60 estimate
  within 10 % (within 3 % with a close talker, which v0.3 development found collapsing to 0.15 s first).
- Loudness target with TRUE PEAK at −1 dBTP (independent BS.1770 measurement): −22.97…−22.98 LUFS for
  −23, −16.10…−16.37 for −16, −14.49…−15.06 for −14; true peak −1.00 dBTP in every case.
- CPU, worst case with every stage on: ~5.3–7.7 % of a core at 44.1/48 kHz (`PERF_v0.3.md`).

### Known limitations
- Breath: breaths made of narrow-band (whistling) noise read as voiced and are left alone; at high
  settings the tail of a weak word-initial fricative longer than ~100 ms can be lowered slightly.
- Room Reduction reduces the room tail but cannot make a far voice dry; it does not remove room noise;
  strong settings can sound processed; it needs LOOKAHEAD 20 ms or more.
- The loudness target is open-loop: when the target needs heavy true-peak limiting, the result falls
  slightly short (for example −15.1 LUFS for −14 on dynamic male speech).
- CPU with every stage on is about 2.5 times the 0.2.1 cost (5.3–7.7 % of a core at 44.1/48 kHz in the
  worst case).
- Everything is still tuned on synthetic material; the effort cues were checked on real singers, not on
  real speech; listening tests and DAW tests are still to do.

## [0.2.1] — 2026-12-20

Better recognition of vocal effort in distance compensation.

### Added
- **Pitch as a second effort cue.** A deterministic YIN pitch tracker (de Cheveigné & Kawahara
  2002; decimated to about 8 kHz, 25 ms window, 10 ms hop, fixed memory, no allocation) measures F0
  over periodic vowel nuclei. A level drop with a lower pitch is read as reduced vocal effort (effort
  raises F0 by about 5 Hz per dB, Liénard & Di Benedetto 1999); a drop with unchanged pitch and
  timbre is read as distance. The pitch and spectral-tilt cues are combined so that either one is
  enough. The pitch cue is off in the Singing mode, where pitch follows the melody.
- Telemetry columns `f0`, `periodicity` and `distance_pitch_drop` in the offline renderer.
- M10 measures vocal effort changes on two corpora: tilt only (the singing case) and tilt plus the
  pitch change of lower effort (same content, F0 lowered by 0.25 semitones per dB).
- 5 new automated tests (81 in total): pitch accuracy at 44.1 / 48 / 96 kHz, noise and silence,
  pitch changes; effort recognised from pitch in speech but not in the Singing mode; migration of
  distance references saved by v0.2.0.

### Changed
- The distance gain follows a 0.6 s level measured on vowel nuclei only. v0.2.0 used a 150/600 ms
  power envelope that chased word-to-word level changes (a passage 5 dB softer showed deficits of up
  to 11.8 dB, and the gain rose on them).
- The close-voice references accept a softer passage up to 2.5 times faster when the effort
  evidence is clear (without evidence they keep their 4 s average), and they freeze on the largest of
  a fast, a medium and a slow level deficit.
- Deficits below about 5 dB are left to the leveler: the cues are too small there to tell effort
  from distance.
- Tilt slope of the effort model 0.3 → 0.2 dB/dB (what the engine actually measures).
- Session state: the learned distance reference also stores the pitch reference and a
  `levelMedium` value. Sessions saved by v0.2.0 keep their learned level and timbre reference; the
  pitch cue stays off for them until the next LEARN CLOSE.
- Analysis: the crossfades of the room and effort simulation no longer fade the first and last
  half-window of a corpus towards 0.5.

### Measured (M10, synthetic labelled material, Effort Guard 75 %)
- Effort leak (fraction of a deliberate effort drop that is undone, −5 / −8 / −12 dB): tilt-only
  corpus 15 / 7 / 15 % (v0.2.0: 21 / 27 / 36 %); with the pitch change of speech 23 / 4 / 7 %. A slow
  compressor making the same average correction undoes 67–71 %.
- Distance (cardioid, close − far level): 40 cm 15.6 → 3.3 dB (v0.2.0: 3.2), 25 cm 13.1 → 1.7 dB
  (2.3), 80 cm 19.3 → 7.2 dB (6.8, limited by the noise margin); omni 40 / 80 / 25 cm residuals
  1.5 / 4.5 / 3.5 dB (v0.2.0: 2.0 / 4.4 / 2.8). Room noise lifted in distant pauses 11.7 / 10.9 dB
  (12.2 / 11.2).
- CPU unchanged within the run-to-run spread: ~2.2–2.7 % of a core at 44.1/48 kHz in the worst case
  (`Analysis/Reports/PERF_v0.2.1.md`).

### Known limitations
- In speech, intonation also moves F0 (questions, emphasis): a passage that is both lower and
  softer counts as effort even if the talker moved away. Whispers and creaky voice have no pitch;
  narrow-band (telephone) audio keeps only the pitch cue.
- The slow cues average 2 s of vowel nuclei, about 6–7 s of speech: after a change they carry the
  previous passage for several seconds, so short effort changes still leak (15–23 % for a 5 dB
  change in the measurements).
- Distance changes that cost less than about 5 dB are left to the leveler.
- All tuning and measurements use synthetic material; calibration with real recordings and
  listening tests are still to do.

## [0.2.0] — 2026-12-20

Syllable leveling, distance compensation and optional lookahead.

### Added
- **Syllable-Synchronous Gain (engine H)**: brings strong and weak syllables to a common level with
  one gain per syllable, held over its vocalic nucleus, so each syllable keeps its own shape.
  Causal nucleus detection with dB hysteresis and voicing gates, loudness-based syllable level, a
  robust recursive reference, a tolerance dead band for natural stress contrast, a Target control
  (strong down to weak, typical, weak up to strong), separate Max Boost / Max Cut, a 20 dB noise
  margin on boosts, relaxation to 0 dB between nuclei. Controls: Syllable, Target, Max Boost,
  Max Cut, Tolerance, Speed, Sensitivity, Context.
- **Distance Compensation (engine I)**: restores the level of a voice that moved away from the
  microphone while leaving deliberate changes of vocal effort largely alone (spectral-tilt
  consistency with vocal effort as the discriminating cue, modulation depth as a secondary room
  cue), optional low-end restoration of the lost proximity effect, hold in pauses, noise margin,
  LEARN CLOSE / AUTO REFERENCE with the learned reference saved in the session. Controls: Distance,
  Max Gain, Response, Effort Guard, Proximity.
- **Optional lookahead** (Off, 5, 10, 20, 30, 40 ms), reported to the host as latency; dry, mix and
  bypass paths are delayed alike; gain reductions are shaped so they are in place when the event
  reaches the output; click-free changes. Zero latency remains the default.
- **GUI**: Syllable and Distance knobs on the main row; the advanced section is now organised in
  DYNAMICS / SYLLABLE / DISTANCE pages with live read-outs; LOOKAHEAD selector; a syllable/distance
  lane in the dynamics view; SYLLABLE and DISTANCE status LEDs; latency shown in the status bar.
- **16 new factory presets** in the new *Syllable and Distance* category (139 in total); every
  existing preset received an explicit setting for the two new engines.
- **Measurements**: milestone M10 report (`Analysis/Reports/M10_REPORT.md`) with labelled syllable
  corpora and a first-order room / proximity-effect / vocal-effort simulation, equal-work
  comparisons against conventional compressors and ablations. At the same within-phrase syllable
  spread as fast compressors, the syllable engine leaves a smaller difference between adjacent
  syllables (1.75 vs 2.55–2.90 dB on male speech), does not lift pauses (−0.45 vs +4.6–5.5 dB) and
  changes the consonant/vowel ratio far less. The distance engine recovers ~12 dB of a 15.6 dB drop
  (40 cm from a cardioid) and lets 21–36 % of a deliberate effort drop through, against 67–70 % for
  a slow compressor making the same correction.
- Telemetry columns for the new engines (syllable gain, nucleus, distance gain, effort evidence,
  deficit, tilt and tilt drop) in the offline renderer; `zygote_perf` measures the worst case with
  every engine and the lookahead (about twice the v0.1 cost: ~2.3–3.3 % of a core at 44.1/48 kHz).
- 18 new automated tests (76 in total).

### Changed
- The noise-floor estimate now uses minimum statistics over 8 s. v0.1 started it from an uncharged
  envelope and let it rise at 2 dB/s, which left the floor far below the real noise for many seconds
  and made every SNR guard built on it too permissive. This slightly changes v0.1 behaviour in the
  first seconds of a session and after silence-to-noise transitions.
- 39 parameters (14 new, all off by default). State version 2.

### Fixed
- Sessions saved by an older version now load every parameter they do not contain at its default
  (JUCE would keep the current value of the instance); v0.1 sessions sound exactly as saved.
- `processBlockBypassed` keeps the reported latency.

### Known limitations
- Both new engines were tuned and measured on synthetic, labelled material (synthetic voice,
  first-order room model): calibration with real recordings and listening tests are still to do.
- At zero latency the gain of a weak syllable arrives after the start of the syllable (gain
  variation inside a syllable 0.53 dB vs 0.12 dB with 20 ms of lookahead); use 20–40 ms of lookahead
  for the best result. In singing use Sensitivity 6 dB (the Singing mode's value), or vibrato splits
  long notes.
- Distance compensation does not remove room reverberation; in noisy rooms the noise margin limits
  the correction of very distant voices, and in the pauses of distant passages the room noise rises
  by the gain applied; the effort guard is imperfect (15–36 % leak in the measurements); in singing a
  register change can be read as an effort change (raise Effort Guard, use LEARN CLOSE).

## [0.1.0] — 2026-12-20

First public release (early development).

### Added
- **AVDA engine** (ZYGOTE Adaptive Vocal Dynamics Architecture), JUCE-independent C++20 library:
  peak control with a safety limiter referred to the real output, vocal leveler with two-state
  history-dependent release, pause/breath gain freeze, articulation relief and optional lift,
  articulation, sibilance and plosive detectors driving sidechain masks, gain coordinator with a
  soft budget, voice-activity / noise-floor / phrase-level memory.
- **Seven operating modes** as DSP strategies: Natural, Studio, Intimate, Broadcast, Singing,
  Power Vocal, Transparent.
- **Split-band de-esser** for excessive sibilance and **dynamic low shelf** active only during pops.
- **AUTO mode**: deterministic voice statistics, recommendations with hysteresis, manual override,
  Auto Amount, Apply Recommended.
- **Optional circuit-inspired colour**: FET-inspired (even harmonic growing with gain reduction) and
  transformer-inspired (low-frequency saturation); exact identity when off.
- **123 factory presets** in 8 categories; user presets, favourites, rename, duplicate, delete.
- **User interface**: level and gain-reduction meters, scrolling dynamics view with separate
  contributions per engine, engine status, mode selector, preset browser, advanced section,
  resizable window, keyboard focus and tooltips.
- **VST3** (Windows x64) and **Standalone** builds; zero latency; 44.1–192 kHz; mono and stereo.
- **Verification**: 58 automated tests (DSP, plug-in integration, preset regression, AUTO, hosting
  of the built VST3); Python measurement harness with conventional baselines and a labelled
  synthetic vocal corpus; CPU measurement tool.
- **Documentation**: research report, DSP mathematics, architecture, measurement protocol, user
  manual, roadmap and development log (in Italian); English README.

### Known limitations
- No lookahead; detector thresholds tuned on a synthetic corpus only; pops with energy mainly above
  60 Hz are detected less reliably; not yet validated with listening tests or in every host;
  binaries are not code-signed.

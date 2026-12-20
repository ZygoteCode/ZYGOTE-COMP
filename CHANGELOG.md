# Changelog

All notable changes to ZYGOTE COMP are documented here. Versions follow
[Semantic Versioning](https://semver.org/); while the major version is 0 the software is in initial
development and parameters or presets may still change.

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

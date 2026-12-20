# Changelog

All notable changes to ZYGOTE COMP are documented here. Versions follow
[Semantic Versioning](https://semver.org/); while the major version is 0 the software is in initial
development and parameters or presets may still change.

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

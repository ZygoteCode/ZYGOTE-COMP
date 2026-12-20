# Changelog

All notable changes to ZYGOTE COMP are documented here. Versions follow
[Semantic Versioning](https://semver.org/); while the major version is 0 the software is in initial
development and parameters or presets may still change.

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

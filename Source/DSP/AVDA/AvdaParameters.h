#pragma once

#include "DSP/CircuitModels/CharacterStage.h"

#include <cstdint>

namespace zygote::dsp
{
/** Operating modes. Each mode is a DSP *strategy* (internal constants and composition rules,
    docs/DSP_MATHEMATICS.md section 6), not a set of user-parameter values. */
enum class AvdaMode : std::uint8_t
{
    Natural = 0,
    Studio,
    Intimate,
    Broadcast,
    Singing,
    PowerVocal,
    Transparent,
    Count
};

inline constexpr int kNumModes = static_cast<int> (AvdaMode::Count);

/** Delivery loudness targets (index -> LUFS, BS.1770 integrated loudness); index 0 = off.
    -23: EBU R128 broadcast; -19: mono podcast file (AES TD1004, plays like -16 in stereo);
    -16: podcast; -14: streaming platforms. */
inline constexpr double kLoudnessTargetLufs[] = { 0.0, -23.0, -19.0, -16.0, -14.0 };
inline constexpr int kNumLoudnessTargets = 5;

const char* modeName (AvdaMode mode) noexcept;

/** User-facing parameters in natural units. Always honoured exactly, in every mode. */
struct AvdaParameters
{
    AvdaMode mode = AvdaMode::Studio;

    double amount          = 1.0;     // 0..1, depth of every dynamic action (dB-domain scaling)
    double thresholdDb     = -24.0;   // leveler threshold, power dB (full-scale sine = -3.01 dB)
    double ratio           = 3.0;     // 1..20
    double kneeDb          = 8.0;     // 0..24
    double attackMs        = 8.0;     // leveler attack time constant
    double releaseMs       = 120.0;   // leveler fast release time constant
    double peakCeilingDb   = 14.0;    // peak threshold relative to threshold (dB)

    double articulation    = 0.6;     // 0..1
    double sibilance       = 0.7;     // 0..1, sidechain protection strength
    double deEssDb         = 0.0;     // 0..12, maximum split-band sibilance cut
    double sibilanceFreqHz = 6000.0;  // 3000..12000
    double plosive         = 0.7;     // 0..1, sidechain protection strength
    double plosiveCutDb    = 6.0;     // 0..18, maximum dynamic low-shelf cut
    double plosiveFreqHz   = 150.0;   // 60..300
    double phraseMemory    = 0.6;     // 0..1, release memory and pause freeze
    double liftDb          = 0.0;     // 0..12, maximum upward leveling
    double sidechainHpfHz  = 80.0;    // 20..300
    bool   autoGain        = false;
    CharacterType character = CharacterType::Off; // optional colouration, off by default
    double drive           = 0.0;     // 0..1

    // H — Syllable-Synchronous Gain (DSP_MATHEMATICS section 11). Off by default.
    double syllable              = 0.0;   // 0..1, fraction of the syllable-level deviation corrected
    double syllableTarget        = 0.5;   // 0..1, quantile of recent syllable levels used as target
    double syllableMaxBoostDb    = 6.0;   // 0..12
    double syllableMaxCutDb      = 6.0;   // 0..12
    double syllableSpeedMs       = 10.0;  // 2..50, transition time constant
    double syllableSensitivityDb = 4.0;   // 2..12, nucleus dip/rise hysteresis
    int    syllableContext       = 9;     // 3..25 syllables
    double syllableToleranceDb   = 1.0;   // 0..6, deviations kept as natural stress contrast

    // I — Distance Compensation (DSP_MATHEMATICS section 12). Off by default.
    double distance            = 0.0;     // 0..1
    double distanceMaxGainDb   = 12.0;    // 0..18
    double distanceResponseS   = 1.0;     // 0.2..5
    double distanceGuard       = 0.75;    // 0..1, protection of deliberate vocal-effort changes
    double proximityRestore    = 0.0;     // 0..1, low-frequency restoration per dB of distance gain

    // v0.3 (DSP_MATHEMATICS sections 14-16). Every stage off by default.
    double breathDb            = 0.0;     // 0..20, maximum attenuation of breaths
    double room                = 0.0;     // 0..1, late-reverberation reduction (needs >= 20 ms lookahead)
    int    loudnessTarget      = 0;       // index into kLoudnessTargetLufs; 0 = off
    bool   truePeak            = false;   // oversampled true-peak ceiling (adds latency)
    double truePeakCeilingDb   = -1.0;    // -9..0 dBTP

    // Optional lookahead (DSP_MATHEMATICS section 13): 0 = zero latency (default).
    double lookaheadMs         = 0.0;     // 0..40

    // v0.5: smart loudness (DSP_MATHEMATICS section 18). 0 = off: the engine of 0.4.1, bit for bit.
    double loudness            = 0.0;     // 0..1, how far phrases are brought to one loudness
    double noiseGuard          = 1.0;     // 0..1, gain taken back where nobody speaks (with loudness > 0 only)

    // v0.4: monitoring and routing (not part of a sound: presets leave them alone).
    bool   delta               = false;   // output = processed - bypass signal (what the processing changes)
    bool   bypassMatch         = false;   // bypass at the processed loudness (level-matched comparison)
    bool   externalSidechain   = false;   // leveler and peak detectors keyed from the side-chain input

    double inputGainDb     = 0.0;
    double outputGainDb    = 0.0;
    double mix             = 1.0;     // 0..1
    bool   bypass          = false;
};

/** Internal per-mode constants. Values are documented design choices to be calibrated by
    measurement (docs/DSP_MATHEMATICS.md section 6). */
struct ModeStrategy
{
    double levelerRmsMs;            // leveler mean-square detector time constant
    bool   memoryEnabled;           // two-state release memory
    double memoryTauS;              // memory time constant
    double freezeStrength;          // 0..1, release freeze in pauses / low-level segments
    double reliefAlpha;             // articulation relief factor
    double reliefMaxDb;             // articulation relief cap
    double peakRatio;
    double peakKneeDb;
    double peakAttackMs;
    double peakReleaseMs;           // base release of the peak engine
    double densityBeta;             // density-adaptive peak release factor
    double articulationAllowanceDb; // peak threshold raise during consonants
    double articulationMaskWeight;  // kappa_a, HF mask of the leveler during consonants
    double safetyMarginDb;          // safety limiter above the peak threshold
    double liftAlpha;               // fraction of the level deficit restored by lift
};

ModeStrategy strategyFor (AvdaMode mode) noexcept;

/** Suggested user-parameter values when a mode is picked in the user interface. */
AvdaParameters modeDefaults (AvdaMode mode) noexcept;

} // namespace zygote::dsp

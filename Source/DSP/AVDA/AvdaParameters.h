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

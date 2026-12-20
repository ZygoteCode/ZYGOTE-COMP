#pragma once

#include "DSP/Core/OnePole.h"
#include "DSP/Spectral/Svf.h"

#include <array>
#include <cstdint>

namespace zygote::dsp
{
/** Conventional compressors used as baselines in every AVDA comparison
    (docs/DSP_MATHEMATICS.md section 8, docs/MEASUREMENT_PROTOCOL.md section 5).
    They share the primitives of AVDA so that comparisons isolate the architecture.

    A   PeakDecoupled  feed-forward, log-domain peak detector after the gain computer, smooth
                       decoupled ballistics: the design recommended by Giannoulis et al. 2012
    A'  PeakBranching  as A with smooth branching ballistics (exact time constants)
    B   Rms            one-pole mean-square detector, smooth branching ballistics
                       (soft knee when kneeDb > 0)
    C   CrestAdaptive  crest-factor automatic attack/release (Giannoulis et al. 2013):
                       tauA = 2 tauAmax / CF^2, tauR = 2 tauRmax / CF^2 - tauA
    D   DualRelease    RMS + two stacked smoothers, GR = max(fast, slow); the slow stage charges
                       only under sustained compression (program-dependent release)
    E   DualFrontEnd   slow AGC with gate freeze plus a fast override acting only when the output
                       exceeds the slow running level by a margin (8 dB in Moore's design)

    Channel linking: peak = max over channels of |x|, power = mean over channels of x^2.
    Gain reduction (GR) is in dB, >= 0. */
enum class BaselineType : std::uint8_t
{
    PeakDecoupled,
    PeakBranching,
    Rms,
    CrestAdaptive,
    DualRelease,
    DualFrontEnd
};

struct BaselineSettings
{
    BaselineType type = BaselineType::Rms;

    double thresholdDb = -24.0;
    double ratio       = 4.0;
    double kneeDb      = 0.0;
    double attackMs    = 5.0;
    double releaseMs   = 100.0;
    double rmsMs       = 10.0;   // mean-square detector time constant (B, D, E)
    double makeupDb    = 0.0;
    double sidechainHpfHz = 0.0; // detector high-pass (2nd order); 0 = off. Standard on many compressors.

    // D: slow stage of the dual release (our documented choice; the literature gives no values).
    double slowAttackMs  = 150.0;
    double slowReleaseMs = 1000.0;

    // C: crest-factor law constants from Giannoulis et al. 2013.
    double crestTauMs        = 200.0;
    double crestMaxAttackMs  = 80.0;
    double crestMaxReleaseMs = 1000.0;
    double crestMinTimeMs    = 0.05; // floor so time constants never collapse to zero

    // E: dual front-end.
    double feSlowAttackMs        = 300.0;
    double feSlowReleaseMs       = 2000.0;
    double feRunningLevelMs      = 1000.0;
    double feMarginDb            = 8.0;
    double feFastAttackMs        = 1.0;
    double feFastReleaseMs       = 80.0;
    double feGateBelowThresholdDb = 25.0; // freeze slow release when the level is this far below T
};

class BaselineCompressor
{
public:
    void prepare (double sampleRate, int maxChannels) noexcept;
    void reset() noexcept;
    void setSettings (const BaselineSettings& newSettings) noexcept;
    [[nodiscard]] const BaselineSettings& getSettings() const noexcept { return settings; }

    /** In-place processing. grOut (optional, numSamples long) receives the per-sample GR in dB. */
    void process (float* const* channels, int numChannels, int numSamples, float* grOut = nullptr) noexcept;

    [[nodiscard]] double getGainReductionDb() const noexcept { return lastGr; }

private:
    double computeGainReduction (double peakAbs, double meanSquare) noexcept;
    double staticGr (double levelDb) const noexcept;

    static constexpr int kMaxChannels = 8;

    BaselineSettings settings;
    double fs = 48000.0;

    std::array<Svf, kMaxChannels> sidechainHpf {};
    OnePole meanSquare;
    SmoothDecoupled decoupled;
    AttackRelease branching;

    // C
    double crestAlpha = 0.0, crestPeakSq = 0.0, crestRmsSq = 0.0;

    // D
    AttackRelease slowStage;

    // E
    AttackRelease feSlow;
    double feSlowAttackCoeff = 0.0;
    OnePole feRunning;
    SmoothDecoupled feFast;

    double lastGr = 0.0;
};

} // namespace zygote::dsp

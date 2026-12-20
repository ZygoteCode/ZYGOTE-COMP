#pragma once

#include "DSP/Core/OnePole.h"
#include "DSP/Dynamics/GainComputer.h"

namespace zygote::dsp
{
/** B — Vocal Leveling Engine (docs/DSP_MATHEMATICS.md section 4.2).

        e_lev  one-pole mean square of the composite, high-passed sidechain   (tau = rms)
        GR*    soft-knee static curve of L_lev
        g_f    smooth branching smoother (exact attack / fast release)
        g_m    memory: follows g_f with tau_M in both directions
        GR     max(g_f, kappa * g_m)

    A short event barely charges g_m, so release follows the fast constant; after sustained
    compression g_m ~ g_f and release becomes two-stage (fast down to kappa * GR, then slow).
    freeze f in [0, 1] (gated leveling) moves both release time constants geometrically towards a
    5 s drift: tau_eff = tau^(1-f) * tau_drift^f. A geometric (log-time) interpolation is used
    because interpolating the coefficients linearly is dominated by the faster constant: with
    f = 0.5 it would only double a 120 ms release (first M3 measurement, DEVELOPMENT_LOG).
    The articulation relief is applied by the caller. */
class LevelingEngine
{
public:
    struct Config
    {
        double thresholdDb, ratio, kneeDb;
        double memoryAmount; // kappa in [0, 1]; 0 disables the memory stage
    };

    static constexpr double kDriftSeconds = 5.0;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        reset();
    }

    void reset() noexcept
    {
        meanSquare.reset();
        gFast = gMemory = 0.0;
        levelDbValue = kFloorDb;
    }

    void setTimeConstants (double attackS, double releaseS, double memoryTauS, double rmsS) noexcept
    {
        aAttack = onePoleCoefficient (attackS, fs);
        releaseTau = std::max (releaseS, 1.0e-4);
        memoryTau = std::max (memoryTauS, 1.0e-4);
        aMemory = onePoleCoefficient (memoryTau, fs);
        meanSquare.setTimeConstant (rmsS, fs);
        setFreeze (freezeValue, true);
    }

    /** Updates the release coefficients for freeze f (called at control rate). */
    void setFreeze (double freeze, bool force = false) noexcept
    {
        const double f = clamp01 (freeze);
        if (! force && std::abs (f - freezeValue) < 1.0e-4)
            return;
        freezeValue = f;
        const double tauRel = std::pow (releaseTau, 1.0 - f) * std::pow (std::max (kDriftSeconds, releaseTau), f);
        const double tauMem = std::pow (memoryTau, 1.0 - f) * std::pow (std::max (kDriftSeconds, memoryTau), f);
        aReleaseEff = onePoleCoefficient (tauRel, fs);
        aMemoryDischarge = onePoleCoefficient (tauMem, fs);
    }

    /** sidechainPower: mean over channels of the squared composite sidechain. Returns GR (dB). */
    double process (double sidechainPower, const Config& cfg) noexcept
    {
        levelDbValue = powerToDb (meanSquare.process (sidechainPower));
        const double demand = softKneeGainReduction (levelDbValue, cfg.thresholdDb, cfg.ratio, cfg.kneeDb);

        gFast = demand + ((demand > gFast) ? aAttack : aReleaseEff) * (gFast - demand);
        gMemory = gFast + ((gFast > gMemory) ? aMemory : aMemoryDischarge) * (gMemory - gFast);

        return std::max (gFast, clamp01 (cfg.memoryAmount) * gMemory);
    }

    /** Convenience for tests: sets the freeze and processes one sample. */
    double process (double sidechainPower, const Config& cfg, double freeze) noexcept
    {
        setFreeze (freeze);
        return process (sidechainPower, cfg);
    }

    [[nodiscard]] double levelDb() const noexcept { return levelDbValue; }
    [[nodiscard]] double fastState() const noexcept { return gFast; }
    [[nodiscard]] double memoryState() const noexcept { return gMemory; }

private:
    double fs = 48000.0;
    OnePole meanSquare;
    double aAttack = 0.0, aMemory = 0.0, aReleaseEff = 0.0, aMemoryDischarge = 0.0;
    double releaseTau = 0.12, memoryTau = 1.2, freezeValue = 0.0;
    double gFast = 0.0, gMemory = 0.0;
    double levelDbValue = kFloorDb;
};

//==================================================================================================
/** A — Peak Control Engine (docs/DSP_MATHEMATICS.md section 4.1). Two smooth-decoupled detectors
    share the ballistics: the main one on the masked peak level, the safety limiter on the full
    signal. Both levels are given in the post-leveler domain by the caller. */
class PeakEngine
{
public:
    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        reset();
    }
    void reset() noexcept
    {
        main.reset();
        safety.reset();
        demandActive = false;
    }

    void setAttack (double attackS) noexcept { aAttack = onePoleCoefficient (attackS, fs); }

    double process (double peakDb, double peakThresholdDb, double ratio, double kneeDb, double safetyPeakDb,
                    double safetyThresholdDb, double releaseCoefficient) noexcept
    {
        const double demand = softKneeGainReduction (peakDb, peakThresholdDb, ratio, kneeDb);
        const double safetyDemand = softKneeGainReduction (safetyPeakDb, safetyThresholdDb, 1.0e9, 2.0);
        demandActive = demand > 0.5;
        const double g = main.process (demand, aAttack, releaseCoefficient);
        const double s = safety.process (safetyDemand, aAttack, releaseCoefficient);
        return std::max (g, s);
    }

    [[nodiscard]] bool isDemandActive() const noexcept { return demandActive; }

private:
    double fs = 48000.0;
    double aAttack = 0.0;
    SmoothDecoupled main, safety;
    bool demandActive = false;
};

} // namespace zygote::dsp

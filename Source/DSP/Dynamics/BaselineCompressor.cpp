#include "DSP/Dynamics/BaselineCompressor.h"

#include "DSP/Dynamics/GainComputer.h"

namespace zygote::dsp
{
namespace
{
    constexpr double ms (double milliseconds) noexcept { return milliseconds * 1.0e-3; }
} // namespace

void BaselineCompressor::prepare (double sampleRate, int /*maxChannels*/) noexcept
{
    fs = sampleRate;
    setSettings (settings);
    reset();
}

void BaselineCompressor::reset() noexcept
{
    for (auto& f : sidechainHpf)
        f.reset();
    meanSquare.reset();
    decoupled.reset();
    branching.reset();
    crestPeakSq = crestRmsSq = 0.0;
    slowStage.reset();
    feSlow.reset();
    feRunning.reset (settings.thresholdDb);
    feFast.reset();
    lastGr = 0.0;
}

void BaselineCompressor::setSettings (const BaselineSettings& s) noexcept
{
    settings = s;
    if (s.sidechainHpfHz > 0.0)
        for (auto& f : sidechainHpf)
            f.setParameters (s.sidechainHpfHz, 0.70710678118654752440, fs);
    meanSquare.setTimeConstant (ms (s.rmsMs), fs);
    decoupled.setTimes (ms (s.attackMs), ms (s.releaseMs), fs);
    branching.setTimes (ms (s.attackMs), ms (s.releaseMs), fs);
    crestAlpha = onePoleCoefficient (ms (s.crestTauMs), fs);
    slowStage.setTimes (ms (s.slowAttackMs), ms (s.slowReleaseMs), fs);
    feSlow.setTimes (ms (s.feSlowAttackMs), ms (s.feSlowReleaseMs), fs);
    feSlowAttackCoeff = onePoleCoefficient (ms (s.feSlowAttackMs), fs);
    feRunning.setTimeConstant (ms (s.feRunningLevelMs), fs);
    feFast.setTimes (ms (s.feFastAttackMs), ms (s.feFastReleaseMs), fs);
}

double BaselineCompressor::staticGr (double levelDb) const noexcept
{
    return softKneeGainReduction (levelDb, settings.thresholdDb, settings.ratio, settings.kneeDb);
}

double BaselineCompressor::computeGainReduction (double peakAbs, double meanSq) noexcept
{
    switch (settings.type)
    {
        case BaselineType::PeakDecoupled:
            return decoupled.process (staticGr (amplitudeToDb (peakAbs)));

        case BaselineType::PeakBranching:
            return branching.process (staticGr (amplitudeToDb (peakAbs)));

        case BaselineType::Rms:
            return branching.process (staticGr (powerToDb (meanSquare.process (meanSq))));

        case BaselineType::CrestAdaptive:
        {
            // Crest factor detector (Giannoulis et al. 2013): squared peak with instantaneous
            // attack and smooth release, squared RMS with the same time constant.
            crestPeakSq = std::max (meanSq, crestAlpha * crestPeakSq + (1.0 - crestAlpha) * meanSq);
            crestRmsSq  = crestAlpha * crestRmsSq + (1.0 - crestAlpha) * meanSq;
            const double cf2 = (crestRmsSq > kMinPower) ? std::max (crestPeakSq / crestRmsSq, 1.0) : 2.0;

            const double minTau = ms (settings.crestMinTimeMs);
            const double tauA = std::max (2.0 * ms (settings.crestMaxAttackMs) / cf2, minTau);
            const double tauR = std::max (2.0 * ms (settings.crestMaxReleaseMs) / cf2 - tauA, minTau);
            return decoupled.process (staticGr (amplitudeToDb (peakAbs)),
                                      onePoleCoefficient (tauA, fs),
                                      onePoleCoefficient (tauR, fs));
        }

        case BaselineType::DualRelease:
        {
            const double demand = staticGr (powerToDb (meanSquare.process (meanSq)));
            const double fast = branching.process (demand);
            const double slow = slowStage.process (demand);
            return std::max (fast, slow);
        }

        case BaselineType::DualFrontEnd:
        {
            const double level  = powerToDb (meanSquare.process (meanSq));
            const double demand = staticGr (level);

            // Slow AGC; below the gate the release is frozen (gain may only decrease).
            const bool gated = level < settings.thresholdDb - settings.feGateBelowThresholdDb;
            double slow = feSlow.value();
            if (gated)
            {
                if (demand > slow)
                    slow = demand + feSlowAttackCoeff * (slow - demand);
                feSlow.reset (slow);
            }
            else
            {
                slow = feSlow.process (demand);
            }

            // Fast override: only the part of the momentary output that exceeds the running
            // output level of the slow system by more than the margin.
            const double outLevel = level - slow;
            const double running  = gated ? feRunning.value() : feRunning.process (outLevel);
            const double fast = feFast.process (std::max (0.0, outLevel - (running + settings.feMarginDb)));
            return slow + fast;
        }
    }
    return 0.0;
}

void BaselineCompressor::process (float* const* channels, int numChannels, int numSamples, float* grOut) noexcept
{
    const double makeup = settings.makeupDb;
    const bool hpf = settings.sidechainHpfHz > 0.0;

    for (int n = 0; n < numSamples; ++n)
    {
        double peakAbs = 0.0, sumSq = 0.0;
        for (int c = 0; c < numChannels; ++c)
        {
            double v = sanitise ((double) channels[c][n]);
            if (hpf && c < kMaxChannels)
                v = sidechainHpf[(std::size_t) c].process (v).hp;
            peakAbs = std::max (peakAbs, std::abs (v));
            sumSq += v * v;
        }
        const double meanSq = (numChannels > 0) ? sumSq / numChannels : 0.0;

        const double gr = computeGainReduction (peakAbs, meanSq);
        const double g  = dbToAmplitude (makeup - gr);

        for (int c = 0; c < numChannels; ++c)
            channels[c][n] = (float) ((double) channels[c][n] * g);

        if (grOut != nullptr)
            grOut[n] = (float) gr;
        lastGr = gr;
    }
}

} // namespace zygote::dsp

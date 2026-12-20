#pragma once

#include "DSP/Core/OnePole.h"
#include "DSP/Dynamics/GainComputer.h"

namespace zygote::dsp
{
/*  Event detectors of AVDA (docs/DSP_MATHEMATICS.md sections 4.3-4.5).
    Every confidence is a product of smoothstep maps of features expressed in dB, so each decision
    reads as "feature X lies between lo and hi dB". All thresholds are documented design choices
    marked [DA CALIBRARE] in the mathematics document.                                            */

/** Tracks how long a condition has held continuously and returns a decay factor once it exceeds
    maxSeconds: 1 inside the limit, exp(-(t - max) / tau) after it. */
class DurationGuard
{
public:
    void prepare (double sampleRate, double maxSeconds, double decaySeconds) noexcept
    {
        fs = sampleRate;
        maxSamples = maxSeconds * fs;
        invDecaySamples = 1.0 / std::max (decaySeconds * fs, 1.0);
        count = 0.0;
    }
    void reset() noexcept { count = 0.0; }

    double process (bool condition) noexcept
    {
        count = condition ? count + 1.0 : 0.0;
        return (count <= maxSamples) ? 1.0 : std::exp (-(count - maxSamples) * invDecaySamples);
    }

private:
    double fs = 48000.0, maxSamples = 0.0, invDecaySamples = 0.0, count = 0.0;
};

//==================================================================================================
/** D — Sibilance Protection Engine. Classification by spectral dominance of the sibilance band
    over the body band (level independent); optional de-essing only for sibilance that is
    excessive relative to the phrase's own vowel (body) level. */
class SibilanceDetector
{
public:
    void prepare (double fs) noexcept
    {
        confidence.setTimes (0.0005, 0.020, fs);
        cut.setTimes (0.0003, 0.025, fs);
        reset();
    }
    void reset() noexcept
    {
        confidence.reset();
        cut.reset();
    }

    /** levels in dB; returns the smoothed confidence. cutDemandDb() then holds the de-ess GR. */
    double process (double sibDb, double bodyDb, double floorDb, double phraseBodyDb, bool phraseEstablished,
                    double maxCutDb) noexcept
    {
        const double rho = sibDb - bodyDb;
        const double raw = smoothstep (rho, -10.0, 0.0) * smoothstep (sibDb - floorDb, 6.0, 12.0);
        const double c = confidence.process (raw);

        double demand = 0.0;
        if (maxCutDb > 0.0 && phraseEstablished)
        {
            constexpr double thetaDb = 0.0, ratio = 3.0;
            const double excess = std::max (0.0, sibDb - (phraseBodyDb + thetaDb));
            demand = std::min (maxCutDb, (1.0 - 1.0 / ratio) * excess) * c;
        }
        cutDb = cut.process (demand);
        return c;
    }

    [[nodiscard]] double cutDemandDb() const noexcept { return cutDb; }

private:
    AttackRelease confidence, cut;
    double cutDb = 0.0;
};

//==================================================================================================
/** E — Plosive Management Engine. Detection on the very-low-frequency band (below the pitch):
    dominance over the body band, sudden excess over the recent VLF context, level above floor,
    and a duration guard (pops last 20-100 ms; sustained LF is legitimate content). */
class PlosiveDetector
{
public:
    void prepare (double fs) noexcept
    {
        confidence.setTimes (0.0003, 0.040, fs);
        cut.setTimes (0.0003, 0.040, fs);
        duration.prepare (fs, 0.120, 0.040);
        reset();
    }
    void reset() noexcept
    {
        confidence.reset();
        cut.reset();
        duration.reset();
        cutDb = 0.0;
    }

    double process (double vlfFastDb, double vlfSlowDb, double bodyDb, double floorDb, double maxCutDb) noexcept
    {
        const double rho = vlfFastDb - bodyDb;
        const double delta = vlfFastDb - vlfSlowDb;
        const double guard = duration.process (rho > 0.0);
        const double raw = smoothstep (rho, 0.0, 10.0) * smoothstep (delta, 6.0, 15.0)
                           * smoothstep (vlfFastDb - floorDb, 10.0, 20.0) * guard;
        diag = { rho, delta, vlfFastDb - floorDb, guard, raw };
        const double c = confidence.process (raw);
        const double demand = (maxCutDb > 0.0) ? std::min (maxCutDb, std::max (0.0, delta - 6.0)) * c : 0.0;
        cutDb = cut.process (demand);
        return c;
    }

    [[nodiscard]] double cutDemandDb() const noexcept { return cutDb; }

    /** Last feature values, for diagnostics and calibration. */
    struct Diagnostics
    {
        double rho, delta, aboveFloor, guard, raw;
    };
    [[nodiscard]] const Diagnostics& diagnostics() const noexcept { return diag; }

private:
    AttackRelease confidence, cut;
    DurationGuard duration;
    double cutDb = 0.0;
    Diagnostics diag {};
};

//==================================================================================================
/** C — Articulation Preservation Engine. Consonant onsets: rapid HF energy increase, HF
    dominance over the body band (vowels, even bright ones, are body-dominated, which also keeps
    vibrato from being mistaken for onsets), level above floor; safeguards against sustained HF
    (duration guard) and implausibly dense onsets (rate guard: syllable rates 4.3-9.1/s). */
class ArticulationDetector
{
public:
    void prepare (double fs) noexcept
    {
        confidence.setTimes (0.0005, 0.030, fs);
        duration.prepare (fs, 0.080, 0.040);
        reset();
    }
    void reset() noexcept
    {
        confidence.reset();
        duration.reset();
        armed = true;
        onset = false;
    }

    /** onsetRate: events per second from the phrase memory. Returns the smoothed confidence. */
    double process (double hfFastDb, double hfSlowDb, double bodyDb, double floorDb, double onsetRate) noexcept
    {
        const double novelty = hfFastDb - hfSlowDb;
        const double dominance = hfFastDb - bodyDb;
        const double base = smoothstep (novelty, 3.0, 9.0) * smoothstep (dominance, -12.0, -3.0)
                            * smoothstep (hfFastDb - floorDb, 6.0, 12.0);
        const double guard = duration.process (base > 0.1);
        const double rateGuard = 1.0 - smoothstep (onsetRate, 14.0, 22.0);
        const double raw = base * guard * rateGuard;

        // Onset event = rising edge of the raw confidence through 0.5 (re-armed below 0.2).
        onset = false;
        if (armed && raw > 0.5)
        {
            onset = true;
            armed = false;
        }
        else if (! armed && raw < 0.2)
        {
            armed = true;
        }
        return confidence.process (raw);
    }

    [[nodiscard]] bool onsetEvent() const noexcept { return onset; }

private:
    AttackRelease confidence;
    DurationGuard duration;
    bool armed = true, onset = false;
};

} // namespace zygote::dsp

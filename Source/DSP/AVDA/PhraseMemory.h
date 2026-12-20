#pragma once

#include "DSP/Core/OnePole.h"

namespace zygote::dsp
{
/** F — Phrase Memory Engine (docs/DSP_MATHEMATICS.md section 4.6).

    Deterministic multi-timescale state, updated once per sample:
      1. noise floor: running minimum of the short-term level with a slow rise (fast during the
         first second so that the estimate is acquired quickly), never closer than 20 dB to the
         phrase level once that is established;
      2. voice activity with hysteresis (on above floor + 12 dB and above -70 dBFS, off after
         200 ms below floor + 8 dB: the hangover of ITU-T P.56);
      3. gated phrase level (integration only while active, tau = 2 s with a cumulative-average
         start), for the detector sidechain and for the body band;
      4. low-level (breath) state: S(phrase - shortTerm; 14, 20) — breaths sit 16-29 dB below the
         surrounding speech, stop aspiration only 7-13 dB (RESEARCH section 5);
      5. transient density: leaky event counter (tau = 1 s) mapped to [0, 1] at 8 events/s.
    No semantic recognition of any kind. */
class PhraseMemory
{
public:
    struct Output
    {
        bool active;
        double floorDb;
        double phraseDb;
        double phraseBodyDb;
        double lowLevel;
        double density;
        bool established;
    };

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        slowRise = 2.0 / fs;
        fastRise = 20.0 / fs;
        hangoverSamples = (int) std::lround (0.200 * fs);
        acquisitionSamples = (long long) std::llround (1.0 * fs);
        aDensity = onePoleCoefficient (1.0, fs);
        aPhrase = onePoleCoefficient (2.0, fs);
        reset();
    }

    void reset() noexcept
    {
        floorDb = -80.0;
        active = false;
        hang = 0;
        ePhrase = ePhraseBody = 0.0;
        activeSeconds = 0.0;
        samplesSinceReset = 0;
        densityAcc = 0.0;
    }

    Output process (double shortTermDb, double sidechainPower, double bodyPower, bool onsetEvent) noexcept
    {
        const bool established = activeSeconds >= 0.5;
        const double phraseDb = powerToDb (ePhrase);

        // 1. floor
        const double rise = (samplesSinceReset < acquisitionSamples) ? fastRise : slowRise;
        floorDb = std::min (shortTermDb, floorDb + rise);
        if (established)
            floorDb = std::min (floorDb, phraseDb - 20.0);
        floorDb = std::clamp (floorDb, -110.0, -20.0);
        ++samplesSinceReset;

        // 2. activity with hysteresis and hangover
        if (shortTermDb > floorDb + 12.0 && shortTermDb > -70.0)
        {
            active = true;
            hang = hangoverSamples;
        }
        else if (shortTermDb < floorDb + 8.0)
        {
            if (hang > 0)
                --hang;
            else
                active = false;
        }
        else if (active)
        {
            hang = hangoverSamples;
        }

        // 3. gated phrase integration with cumulative-average start
        if (active)
        {
            activeSeconds += 1.0 / fs;
            const double a = (activeSeconds < 1.95) ? std::exp (-1.0 / ((0.05 + activeSeconds) * fs)) : aPhrase;
            ePhrase = sidechainPower + a * (ePhrase - sidechainPower);
            ePhraseBody = bodyPower + a * (ePhraseBody - bodyPower);
        }

        // 4. low-level (breath) state
        const double lowLevel = established ? smoothstep (phraseDb - shortTermDb, 14.0, 20.0) : 0.0;

        // 5. density: steady state of the leaky counter is rate / (fs (1 - a))
        densityAcc = densityAcc * aDensity + (onsetEvent ? 1.0 : 0.0);
        const double rate = densityAcc * (1.0 - aDensity) * fs;

        return { active, floorDb, phraseDb, powerToDb (ePhraseBody), lowLevel, clamp01 (rate / 8.0), established };
    }

    [[nodiscard]] double onsetRate() const noexcept { return densityAcc * (1.0 - aDensity) * fs; }

private:
    double fs = 48000.0;
    double slowRise = 0.0, fastRise = 0.0;
    int hangoverSamples = 0;
    long long acquisitionSamples = 0;
    double aDensity = 0.0, aPhrase = 0.0;

    double floorDb = -80.0;
    bool active = false;
    int hang = 0;
    double ePhrase = 0.0, ePhraseBody = 0.0;
    double activeSeconds = 0.0;
    long long samplesSinceReset = 0;
    double densityAcc = 0.0;
};

} // namespace zygote::dsp

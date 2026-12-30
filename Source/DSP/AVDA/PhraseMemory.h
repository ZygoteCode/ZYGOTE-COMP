#pragma once

#include "DSP/Core/OnePole.h"

#include <array>

namespace zygote::dsp
{
/** F — Phrase Memory Engine (docs/DSP_MATHEMATICS.md section 4.6).

    Deterministic multi-timescale state, updated once per sample:
      1. noise floor by minimum statistics (after R. Martin, 2001): the minimum of the 30 ms
         short-term level over the last 8 s, kept as 32 sub-window minima of 250 ms (O(1) per
         sample), never closer than 20 dB to the phrase level once that is established. It
         follows a rising noise within 8 s, forgets a single deep dip after 8 s, and in dense
         speech without pauses it keeps the deepest gap of the last 8 s instead of creeping up
         towards the speech. Not updated while the short-term envelope is still charging (first
         90 ms), so it never starts from the uncharged envelope's -120 dB. (v0.1 used a running
         minimum with a 2 dB/s rise started from that uncharged value: for many seconds the floor
         sat far below the real noise and every SNR guard built on it was too permissive.)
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
        hangoverSamples = (int) std::lround (0.200 * fs);
        chargeSamples = (long long) std::llround (0.090 * fs);
        subWindowSamples = std::max (1, (int) std::lround (kSubWindowS * fs));
        aDensity = onePoleCoefficient (1.0, fs);
        aPhrase = onePoleCoefficient (2.0, fs);
        reset();
    }

    void reset() noexcept
    {
        floorDb = kStartFloorDb;
        subMin = ringMin = kNoMinimum;
        subCount = ringWrite = ringFilled = 0;
        ring.fill (kNoMinimum);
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

        // 1. floor (minimum statistics)
        if (samplesSinceReset >= chargeSamples)
        {
            subMin = std::min (subMin, shortTermDb);
            if (++subCount >= subWindowSamples)
            {
                ring[(std::size_t) ringWrite] = subMin;
                ringWrite = (ringWrite + 1) % kSubWindows;
                ringFilled = std::min (ringFilled + 1, kSubWindows);
                ringMin = kNoMinimum;
                for (int i = 0; i < ringFilled; ++i)
                    ringMin = std::min (ringMin, ring[(std::size_t) i]);
                subMin = kNoMinimum;
                subCount = 0;
            }
            const double m = std::min (ringMin, subMin);
            floorDb = (m < kNoMinimum) ? m : kStartFloorDb;
        }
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

    /** Starts from a voice already known (a take that was read): background, phrase levels. */
    void seed (double floorLevelDb, double phraseLevelDb, double phraseBodyLevelDb) noexcept
    {
        floorDb = std::clamp (floorLevelDb, -110.0, -20.0);
        ring.fill (kNoMinimum);
        ring[0] = ringMin = floorDb;
        ringWrite = ringFilled = 1;
        subMin = kNoMinimum;
        subCount = 0;
        samplesSinceReset = 0; // the short-term envelope may still be charging
        if (phraseLevelDb > kFloorDb)
        {
            ePhrase = dbToPower (phraseLevelDb);
            ePhraseBody = dbToPower (phraseBodyLevelDb);
            activeSeconds = 2.0;
        }
    }

    [[nodiscard]] double onsetRate() const noexcept { return densityAcc * (1.0 - aDensity) * fs; }

    static constexpr double kStartFloorDb = -20.0;
    static constexpr int kSubWindows = 32;
    static constexpr double kSubWindowS = 0.25;

private:
    static constexpr double kNoMinimum = 1.0e9;

    double fs = 48000.0;
    int hangoverSamples = 0, subWindowSamples = 1;
    long long chargeSamples = 0;
    double subMin = kNoMinimum, ringMin = kNoMinimum;
    int subCount = 0, ringWrite = 0, ringFilled = 0;
    std::array<double, kSubWindows> ring {};
    double aDensity = 0.0, aPhrase = 0.0;

    double floorDb = kStartFloorDb;
    bool active = false;
    int hang = 0;
    double ePhrase = 0.0, ePhraseBody = 0.0;
    double activeSeconds = 0.0;
    long long samplesSinceReset = 0;
    double densityAcc = 0.0;
};

} // namespace zygote::dsp

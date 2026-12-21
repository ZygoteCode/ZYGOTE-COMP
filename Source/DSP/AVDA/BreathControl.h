#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Core/OnePole.h"

#include <algorithm>

namespace zygote::dsp
{
/** Breath control, docs/DSP_MATHEMATICS.md section 14.

    Attenuates audible breaths by up to the Breath depth while leaving speech, soft syllables and
    consonants alone. Deterministic and causal; every cue is relative to the talker's own phrase
    level and noise floor (RESEARCH section 5: breaths sit 16-29 dB below the surrounding speech,
    last 200-600 ms, are aperiodic and usually fall in the pauses between phrases; stop aspiration
    is 7-13 dB below the vowel and lasts 30-60 ms; /s/ and /sh/ are dominated by the band above
    3 kHz).

      likeness = reference valid
               * S(L_vowel - L_st; 6, 12)             well below the vowels: 30 ms level against the
                                                      talker's vowel-nucleus level (dB average of the
                                                      10 ms K-weighted level over nuclei, 2 s), which
                                                      reads ~5 dB below the vowels' power level (dB
                                                      averaging of stressed and unstressed nuclei and
                                                      of their onsets), so breaths 16-29 dB below the
                                                      vowels sit 11-24 dB below this reference
                                                      (measured on the labelled corpus)
               * S(L_st - floor; 4, 10)               an event above the room noise, not silence
               * (1 - S(periodicity; 0.35, 0.65))     no voice (YIN periodicity)
               * S(L_body - L_hi; -10, -4)            not a sibilant
               * (1 - plosive)
               * S(t_since_voice; 0.02, 0.06)         not glued to a vowel (/h/ inside a word)
      duration = S(run; 0.02, 0.05) (1 - S(run; 0.9, 1.3))
                 run grows while likeness > 0.3 and shrinks four times faster otherwise: shorter
                 events are consonants, longer ones are whispers or noise, not breaths. (With
                 0.5 and S(run; 0.04, 0.08) the detection started only in the middle of the
                 breaths' soft onsets: energy-weighted reduction 3.8-4.5 dB for a 12 dB depth on
                 the labelled corpus, 6.0-7.7 dB now, consonants still within 0.1 dB.)
      demand   = depth * likeness * duration, smoothed (10 ms attack, 40 ms release)

    The processor passes the demand through the same hold-average as every other reduction, so
    with lookahead the attenuation is in place when the breath reaches the output. */
class BreathControl
{
public:
    struct Inputs
    {
        bool referenceValid;   // a vowel-nucleus level exists
        double shortTermDb;    // 30 ms broadband level
        double vowelDb;        // the talker's vowel-nucleus level (2 s average of nuclei)
        double floorDb;        // noise floor (minimum statistics)
        double periodicity;    // YIN periodicity, 0..1
        double bodyDb;         // body-band level
        double hiDb;           // level above 3 kHz
        double plosive;        // plosive confidence, 0..1
    };

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        dt = 1.0 / fs;
        aAttack = onePoleCoefficient (0.010, fs);
        aRelease = onePoleCoefficient (0.040, fs);
        reset();
    }

    void reset() noexcept
    {
        run = 0.0;
        sinceVoice = 0.0;
        confidenceValue = 0.0;
        demand = 0.0;
    }

    /** Attenuation demand in dB (>= 0) for the given depth. */
    double process (const Inputs& in, double depthDb) noexcept
    {
        if (in.periodicity >= kVoicedPeriodicity)
            sinceVoice = 0.0;
        else
            sinceVoice = std::min (sinceVoice + dt, 10.0);

        const double likeness = (in.referenceValid ? 1.0 : 0.0)
                              * smoothstep (in.vowelDb - in.shortTermDb, 6.0, 12.0)
                              * smoothstep (in.shortTermDb - in.floorDb, 4.0, 10.0)
                              * (1.0 - smoothstep (in.periodicity, 0.35, kVoicedPeriodicity))
                              * smoothstep (in.bodyDb - in.hiDb, -10.0, -4.0)
                              * (1.0 - clamp01 (in.plosive))
                              * smoothstep (sinceVoice, 0.02, 0.06);
        if (likeness > kRunThreshold)
            run = std::min (run + dt, kMaxRunS);
        else
            run = std::max (0.0, run - 4.0 * dt);

        const double duration = smoothstep (run, kMinRunLo, kMinRunHi) * (1.0 - smoothstep (run, 0.9, 1.3));
        confidenceValue = likeness * duration;

        const double d = std::max (0.0, depthDb) * confidenceValue;
        demand = d + ((d > demand) ? aAttack : aRelease) * (demand - d);
        return demand;
    }

    [[nodiscard]] double confidence() const noexcept { return confidenceValue; }
    [[nodiscard]] double demandDb() const noexcept { return demand; }

    static constexpr double kVoicedPeriodicity = 0.65;
    static constexpr double kMaxRunS = 2.0;
    static constexpr double kRunThreshold = 0.3, kMinRunLo = 0.02, kMinRunHi = 0.05;

private:
    double fs = 48000.0, dt = 1.0 / 48000.0;
    double aAttack = 0.0, aRelease = 0.0;
    double run = 0.0, sinceVoice = 0.0, confidenceValue = 0.0, demand = 0.0;
};

} // namespace zygote::dsp

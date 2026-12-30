#pragma once

#include "DSP/Core/MinStatistics.h"
#include "DSP/Core/OnePole.h"

#include <algorithm>

namespace zygote::dsp
{
/** Noise guard, docs/DSP_MATHEMATICS.md section 18.5: where nobody speaks, the gain that was added for the voice is
    taken back, as far as the background would be heard.

    With G the gain added so far and n the background (its minimum over 8 s + 4 dB), the background may come out at
    most at max (n, V_out - 50): where the recording had it, or 50 dB below the voice. The excess is the demand, never
    more than G, so the guard cannot make anything quieter than it was recorded.

    When it acts is decided by the level against the voice of the moment, not by an event detector:
        zone   full action up to 3 dB above the background, none 6 dB higher, and never from 22 dB below the voice up
               (soft consonants are 20-30 dB below their vowels, but follow or precede them closely)
        time   not before 0.10 s after the last sound within 18 dB of the voice, full after 0.25 s: words are left
               alone, and what follows a voice at once is masked by it anyway
        moves  40 ms down, 4 ms up: the start of the next sound comes through
    Measured on 19 real takes with an audible background and 12 dB of gain, from 0.2 s after the voice: 5.3 dB of the
    7.0 dB asked for, the voice loses 0.01 dB (0.05 dB in its softest quarter). Per sample, no allocation. */
class NoiseGuard
{
public:
    static constexpr double kBelowVoiceDb = 50.0;   // background that may stay
    static constexpr double kFloorBiasDb = 4.0;     // typical background minus the minimum of its 10 ms level over 8 s
    static constexpr double kPowerAboveMeanDb = 4.0; // the voice's power level minus its dB average over vowels
    static constexpr double kChargeSeconds = 0.1;

    void prepare (double sampleRate) noexcept
    {
        dt = 1.0 / sampleRate;
        aClose = onePoleCoefficient (0.040, sampleRate);
        aOpen = onePoleCoefficient (0.004, sampleRate);
        aVoiceGain = onePoleCoefficient (1.0, sampleRate);
        floor.prepare (sampleRate);
        reset();
    }

    void reset() noexcept
    {
        floor.reset();
        elapsed = 0.0;
        since = 0.0;
        cut = 0.0;
        voiceGain = 0.0;
        voiceGainKnown = false;
    }

    struct Inputs
    {
        double levelDb;      // K-weighted level of the input, 10 ms
        bool voiceKnown;     // `voiceDb` has been measured
        double voiceDb;      // level of the voice of the moment (dB average over its vowels)
        bool nucleus;
        double addedGainDb;  // gain added to the input by the automatic stages at this moment
    };

    /** Attenuation in dB (>= 0). */
    double process (const Inputs& in, double depth) noexcept
    {
        elapsed += dt;
        if (elapsed >= kChargeSeconds)
            floor.process (in.levelDb);
        if (! in.voiceKnown || elapsed < kChargeSeconds)
            return cut;
        if (in.nucleus)
        {
            voiceGain = voiceGainKnown ? in.addedGainDb + aVoiceGain * (voiceGain - in.addedGainDb) : in.addedGainDb;
            voiceGainKnown = true;
        }
        since = in.levelDb > in.voiceDb - 18.0 ? 0.0 : std::min (since + dt, 10.0);

        const double noise = floor.value (in.levelDb) + kFloorBiasDb;
        const double top = std::min (noise + 9.0, in.voiceDb - 22.0), low = std::min (noise + 3.0, top - 3.0);
        const double excess = noise + in.addedGainDb - std::max (noise, in.voiceDb + kPowerAboveMeanDb + voiceGain - kBelowVoiceDb);
        const double want = clamp01 (depth) * std::clamp (excess, 0.0, std::max (in.addedGainDb, 0.0))
                            * smoothstep (top - in.levelDb, 0.0, top - low) * smoothstep (since, 0.10, 0.25);
        cut = want + (want > cut ? aClose : aOpen) * (cut - want);
        if (cut < 1.0e-6)
            cut = 0.0;
        return cut;
    }

    [[nodiscard]] double cutDb() const noexcept { return cut; }

private:
    MinStatistics floor;
    double dt = 1.0 / 48000.0, aClose = 0.0, aOpen = 0.0, aVoiceGain = 0.0;
    double elapsed = 0.0, since = 0.0, cut = 0.0, voiceGain = 0.0;
    bool voiceGainKnown = false;
};

} // namespace zygote::dsp

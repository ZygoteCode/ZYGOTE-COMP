#pragma once

#include "DSP/Loudness/LoudnessModel.h"

#include <algorithm>
#include <cmath>

namespace zygote::dsp
{
/** What is believed of the loudness of the voice at this moment against its usual one, in dB; docs/DSP_MATHEMATICS.md
    section 18.6.

    The level of a phrase cannot be read, only guessed better and better: its first 0.2 s of vowels tell it within 4 dB,
    two seconds within 2 dB, and the phrase before says almost nothing (correlation 0.24 on real voices). So the guess
    starts from "as usual" and moves towards what is heard by as much as the evidence is worth: a Kalman filter for a
    level that wanders back to the usual one, slowly while the voice goes on and quickly in a pause,

        belief <- belief e^(-r dt)          doubt <- spread + (doubt - spread) e^(-2 r dt)
        gain   =  doubt / (doubt + kNoise / (w dt))
        belief <- belief + gain x error     doubt <- (1 - gain) doubt

    w = share of voice (0..1), r between kForgetVoice and kForgetPause by w; error = of the loudness in sones, so that
    the belief is the mean loudness of the phrase and not of its dips. spread, how far the phrases of this voice are from
    each other (dB^2), is learnt from the voice itself: one that keeps its level is hardly followed, one that does not
    is. Nothing here looks for the start or the end of a phrase: every step is a smooth function of w.

    Called every 10 ms; no allocation. */
class PhraseBelief
{
public:
    /** Variance of what one second of voice says about the loudness around it, dB^2 s. */
    static constexpr double kNoise = 8.0;
    static constexpr double kForgetVoice = 0.4, kForgetPause = 3.5; // per second
    static constexpr double kFirstSpreadDb = 3.0;
    static constexpr double kLearnSeconds = 20.0, kLearnAtLeastSeconds = 5.0;

    void reset() noexcept
    {
        belief = learnt = 0.0;
        doubt = spread = kFirstSpreadDb * kFirstSpreadDb;
    }

    /** Something else plays from here on: nothing is known of its phrase; what was learnt of the voice stays. */
    void jump() noexcept
    {
        belief = 0.0;
        doubt = spread;
    }

    /** One tick: `voice` = share of voice, `deviationDb` = loudness now minus the usual one. */
    void update (double voice, double deviationDb) noexcept
    {
        constexpr double dt = LoudnessModel::kTickSeconds, perDb = 0.03 * 2.302585092994046;
        const double keep = std::exp (-(kForgetVoice * voice + kForgetPause * (1.0 - voice)) * dt);
        belief *= keep;
        doubt = spread + (doubt - spread) * keep * keep;
        if (voice <= 0.0)
            return;
        const double error = std::clamp ((std::exp (perDb * (deviationDb - belief)) - 1.0) / perDb, -10.0, 15.0);
        const double share = doubt / (doubt + kNoise / (voice * dt));
        belief += share * error;
        doubt *= 1.0 - share;
        learnt = std::min (learnt + voice * dt, kLearnSeconds);
        spread = std::clamp (spread + (belief * belief + doubt - spread) * voice * dt / std::max (learnt, kLearnAtLeastSeconds), 0.25, 64.0);
        doubt = std::min (doubt, spread);
    }

    [[nodiscard]] double db() const noexcept { return belief; }
    /** How far the phrases of this voice are from its usual loudness (dB, standard deviation), as learnt so far. */
    [[nodiscard]] double spreadDb() const noexcept { return std::sqrt (spread); }

private:
    double belief = 0.0, doubt = kFirstSpreadDb * kFirstSpreadDb, spread = kFirstSpreadDb * kFirstSpreadDb, learnt = 0.0;
};

} // namespace zygote::dsp

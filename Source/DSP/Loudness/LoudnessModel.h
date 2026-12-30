#pragma once

#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::dsp
{
/** What the friction law is told about a voice, live and over a whole take: how much of the sound is voice, and what a
    movement of the gain costs at this moment (docs/DSP_MATHEMATICS.md sections 18.3 and 18.4). Everything is a
    continuous function of two measures, how loud the sound is against the usual loudness of the voice and how much
    its loudness moves by itself: no events, no segments, no classes.

    Constants chosen on half of 31 real takes (songs, amateurs, trained singers, speech, changes of effort) and
    checked on the other half. */
struct LoudnessModel
{
    static constexpr double kTickSeconds = 0.010;

    /** Price of a movement in seconds of a 100 % error of power per dB, times audibility(). */
    static constexpr double kPriceLive = 1.3, kPriceTake = 1.6;
    /** Weak springs towards the gain at rest, live only: per dB and second, with and without voice. */
    static constexpr double kSpringVoice = 0.005, kSpringPause = 0.04;

    /** The change of level that is just noticed in a steady sound (dB); the literature has 1 to 2 dB for voices. */
    static constexpr double kNoticedDb = 1.3;
    /** Share of the voice's own level variance that hides a step (a 1 dB rise of envelope power is detected). */
    static constexpr double kOwnMotion = 0.26;
    static constexpr int kMotionTicks = 14;       // over 140 ms
    static constexpr double kLeastAudibility = 0.06;

    static constexpr double kMaxRideDb = 12.0;    // phrase gain around the gain at rest

    /** Share of voice in a sound `belowUsualDb` under the usual loudness: 1 down to -9 dB, 0 from -22 dB. */
    [[nodiscard]] static double presence (double belowUsualDb) noexcept { return smoothstep (-belowUsualDb, -22.0, -9.0); }

    /** How well a movement of the gain is heard, 0.06 to 1: the louder the sound and the steadier its level, the
        better. variance: of the loudness over kMotionTicks (dB^2). */
    [[nodiscard]] static double audibility (double belowUsualDb, double variance) noexcept
    {
        return std::max (kLeastAudibility, smoothstep (-belowUsualDb, -31.0, -13.0)
                                               / std::sqrt (1.0 + kOwnMotion * variance / (kNoticedDb * kNoticedDb)));
    }

    /** Differences of loudness left to the performer (+- dB) at a depth of 0..1. */
    [[nodiscard]] static double toleranceDb (double depth) noexcept { return 9.0 * std::pow (1.0 - clamp01 (depth), 1.5); }

    /** Loudness doubles every 10 dB. */
    [[nodiscard]] static double toSones (double db) noexcept { return std::pow (10.0, 0.03 * db); }
    [[nodiscard]] static double fromSones (double n) noexcept { return n > 0.0 ? std::log10 (n) / 0.03 : -120.0; }
};

/** Variance of the loudness over the last kMotionTicks ticks; a value is taken as at most 30 dB below the present one,
    so silence does not count as motion without end. */
class LoudnessMotion
{
public:
    void reset() noexcept { count = write = 0; }

    double push (double loudnessDb) noexcept
    {
        ring[(std::size_t) write] = loudnessDb;
        write = (write + 1) % LoudnessModel::kMotionTicks;
        count = std::min (count + 1, LoudnessModel::kMotionTicks);
        double s = 0.0, q = 0.0;
        for (int i = 0; i < count; ++i)
        {
            const double d = std::max (ring[(std::size_t) i] - loudnessDb, -30.0);
            s += d;
            q += d * d;
        }
        return std::max (0.0, q / count - (s / count) * (s / count));
    }

private:
    std::array<double, LoudnessModel::kMotionTicks> ring {};
    int count = 0, write = 0;
};

} // namespace zygote::dsp

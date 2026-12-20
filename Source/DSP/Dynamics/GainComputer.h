#pragma once

#include "DSP/Core/MathUtils.h"

namespace zygote::dsp
{
/** Static downward-compression curve with the quadratic soft knee of Giannoulis, Massberg &
    Reiss (JAES 2012). Returns the gain reduction GR(x) >= 0 in dB for an input level x in dB.

        GR = 0                                   2 (x - T) <  -W
        GR = (1 - 1/R) (x - T + W/2)^2 / (2 W)   |2 (x - T)| <= W
        GR = (1 - 1/R) (x - T)                   2 (x - T) >  W

    Continuous with continuous first derivative (slope 0 -> 1 - 1/R across the knee), monotone
    non-decreasing in x. ratio >= 1; a very large ratio approximates a limiter. */
[[nodiscard]] inline double softKneeGainReduction (double x, double threshold, double ratio, double kneeWidth) noexcept
{
    const double slope = 1.0 - 1.0 / std::max (ratio, 1.0);
    const double over  = x - threshold;

    if (kneeWidth > 0.0)
    {
        if (2.0 * over < -kneeWidth)
            return 0.0;
        if (2.0 * over <= kneeWidth)
        {
            const double t = over + 0.5 * kneeWidth;
            return slope * t * t / (2.0 * kneeWidth);
        }
    }
    else if (over <= 0.0)
    {
        return 0.0;
    }
    return slope * over;
}

/** Soft budget Phi_B(z): identity up to B - K/2, quadratic knee, saturates at exactly B above
    B + K/2. Monotone, C1-continuous and bounded by B. Used by the gain coordinator to cap the
    total gain reduction without the curvature tanh would add to small values. */
[[nodiscard]] inline double softBudget (double z, double budget, double kneeWidth) noexcept
{
    if (! (kneeWidth > 0.0))
        return std::min (z, budget);

    const double lo = budget - 0.5 * kneeWidth;
    if (z <= lo)
        return z;
    if (z >= budget + 0.5 * kneeWidth)
        return budget;

    const double t = z - lo;
    return z - t * t / (2.0 * kneeWidth);
}

} // namespace zygote::dsp

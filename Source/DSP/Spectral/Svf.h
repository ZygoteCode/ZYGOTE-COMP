#pragma once

#include "DSP/Core/MathUtils.h"

namespace zygote::dsp
{
/** Trapezoidal (topology-preserving transform) state-variable filter, after the linear
    trapezoidal SVF derivation published by A. Simper (Cytomic, 2013) and V. Zavalishin,
    "The Art of VA Filter Design".

        g = tan(pi f / fs),  k = 1 / Q
        a1 = 1 / (1 + g (g + k)),  a2 = g a1,  a3 = g a2
        v3 = v0 - ic2;  v1 = a1 ic1 + a2 v3;  v2 = ic2 + a2 ic1 + a3 v3
        ic1 <- 2 v1 - ic1;  ic2 <- 2 v2 - ic2
        lp = v2,  bp = v1,  hp = v0 - k v1 - v2

    Exact complementary identity: lp + k * bp + hp == input (up to rounding). AVDA relies on it to
    build dynamic band cuts y = x - c * band(x) that are bit-identical to x when c == 0.
    Stable for every g > 0, k > 0 and well behaved under coefficient modulation. */
class Svf
{
public:
    struct Outputs
    {
        double lp, bp, hp;
        /** Band-pass normalised to unity gain at the centre frequency: k * bp. */
        double bpNormalised;
    };

    void setParameters (double cutoffHz, double q, double sampleRate) noexcept
    {
        const double f = std::clamp (cutoffHz, 1.0, 0.49 * sampleRate);
        g  = std::tan (kPi * f / sampleRate);
        k  = 1.0 / std::max (q, 1.0e-3);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    void reset() noexcept { ic1 = ic2 = 0.0; }

    Outputs process (double v0) noexcept
    {
        const double v3 = v0 - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        return { v2, v1, v0 - k * v1 - v2, k * v1 };
    }

    [[nodiscard]] double getK() const noexcept { return k; }

private:
    double g = 0.0, k = 1.0, a1 = 0.0, a2 = 0.0, a3 = 0.0;
    double ic1 = 0.0, ic2 = 0.0;
};

} // namespace zygote::dsp

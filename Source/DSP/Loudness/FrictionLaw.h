#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>

namespace zygote::dsp
{
/** The friction law of a gain, docs/DSP_MATHEMATICS.md section 18.2.

    A gain that follows a voice is asked for two opposite things: to bring the voice to its place, and not to be
    heard moving. Over a take the best trajectory minimises

        S[g] = sum_t  w_t phi (l_t + g_t - target)  +  p_t |g_t - g_{t-1}|

    l = loudness, w = how much voice there is, p = the price of one dB of movement at that moment: the inverse of the
    change that would just be noticed. phi is convex; its slope is the relative error of power, 10^(e/10) - 1, limited
    above.

    The slope of the best cost so far, as a function of the gain, is a force F on the gain axis:

        F <- clip (F, -p, +p) + w (min (10^((l + g - target)/10), cap) - 1)

    and all there is to know is where it crosses -p and +p: the bounds [lower, upper]. The best gains are found walking
    backwards from the zero of the last force,

        g_t = clamp (g_{t+1}, bounds of F_t at the price p_{t+1}),

    the exact minimum of S for any prices (the solver of the fused lasso, Johnson 2013). It needs the whole take. Live
    the future is not known and what the last phrase asked for says little about the next one: there the price is the
    same, but the gain follows a belief (PhraseBelief.h).

    The force is kept on a grid of 0.25 dB from -36 to +36 dB (its crossings are interpolated). Fixed storage; about
    a microsecond per step. */
class FrictionLaw
{
public:
    static constexpr double kLowDb = -36.0, kHighDb = 36.0, kStepDb = 0.25;
    static constexpr int kGrid = 289;
    static constexpr double kCap = 8.0;
    static constexpr double kNone = 1.0e9;

    struct Bounds
    {
        double lower = -kNone, upper = kNone;
        [[nodiscard]] double clamp (double g, double tolerance = 0.0) const noexcept
        {
            return std::min (std::max (g, lower - tolerance), upper + tolerance);
        }
    };

    FrictionLaw() noexcept
    {
        for (int i = 0; i < kGrid; ++i)
            ratio[(std::size_t) i] = std::pow (10.0, gainAt (i) / 10.0);
    }

    void reset() noexcept { force.fill (0.0); }

    /** The moment has passed at this price: what is remembered of the past is at most the price of one move. */
    void pass (double price) noexcept
    {
        for (auto& f : force)
            f = std::clamp (f, -price, price);
    }

    /** Evidence: `weight` seconds of voice whose loudness is `deviationDb` above its target at 0 dB of gain. */
    void push (double weight, double deviationDb) noexcept
    {
        const double a = std::pow (10.0, std::clamp (deviationDb, -100.0, 60.0) / 10.0);
        for (int i = 0; i < kGrid; ++i)
            force[(std::size_t) i] += weight * (std::min (a * ratio[(std::size_t) i], kCap) - 1.0);
    }

    /** Where the force crosses -price and +price (the force never decreases along the axis). */
    [[nodiscard]] Bounds bounds (double price) const noexcept
    {
        Bounds b;
        if (force.front() <= -price)
        {
            const auto it = std::upper_bound (force.begin(), force.end(), -price); // first above -price
            const auto i = (std::size_t) (it - force.begin());
            b.lower = i >= (std::size_t) kGrid ? kHighDb
                                               : gainAt ((int) i - 1) + kStepDb * (-price - force[i - 1]) / std::max (force[i] - force[i - 1], 1.0e-12);
        }
        if (force.back() >= price)
        {
            const auto it = std::lower_bound (force.begin(), force.end(), price); // first not below +price
            const auto i = (std::size_t) (it - force.begin());
            b.upper = i == 0 ? kLowDb : gainAt ((int) i - 1) + kStepDb * (price - force[i - 1]) / std::max (force[i] - force[i - 1], 1.0e-12);
        }
        return b;
    }

    /** The whole-take solution: `bounds[t]` taken with the price of the move from t to t + 1, `last` the gain at
        the end (the zero of the final force). Walks backwards; gains[t] is written for every t. */
    static void solveBackwards (std::span<const Bounds> bounds, double last, std::span<double> gains) noexcept
    {
        double g = last;
        for (std::size_t t = bounds.size(); t-- > 0;)
        {
            g = bounds[t].clamp (g);
            gains[t] = g;
        }
    }

    /** Keeps a trajectory within +-tolerance of `gains`, moving as little as possible (the same friction, with the
        corridor given): a deviation inside the tolerance is left to the performer. */
    static void relax (std::span<double> gains, double tolerance) noexcept
    {
        if (gains.empty() || tolerance <= 0.0)
            return;
        double g = std::min (std::max (0.0, gains[0] - tolerance), gains[0] + tolerance);
        for (auto& x : gains)
            x = g = std::min (std::max (g, x - tolerance), x + tolerance);
    }

    [[nodiscard]] static constexpr double gainAt (int i) noexcept { return kLowDb + i * kStepDb; }
    [[nodiscard]] double forceAt (int i) const noexcept { return force[(std::size_t) i]; }

private:
    std::array<double, kGrid> force {}, ratio {};
};

} // namespace zygote::dsp

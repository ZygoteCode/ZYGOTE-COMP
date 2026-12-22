#pragma once

#include "DSP/Core/MathUtils.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace zygote::dsp
{
/** Modified Bessel function of the first kind, order 0, from its power series
    I0(x) = sum_k ((x/2)^k / k!)^2. Used for Kaiser windows (|x| <= 20 converges in < 40 terms). */
[[nodiscard]] inline double besselI0 (double x) noexcept
{
    const double q = 0.25 * x * x;
    double term = 1.0, sum = 1.0;
    for (int k = 1; k < 80; ++k)
    {
        term *= q / ((double) k * (double) k);
        sum += term;
        if (term < 1.0e-17 * sum)
            break;
    }
    return sum;
}

/** The last N input samples as one contiguous run, oldest first: a ring buffer in which every
    sample is written twice (at i and i + N), so FIR kernels read straight arrays. Fixed storage. */
template <int N>
class SampleHistory
{
public:
    static_assert (N > 0, "SampleHistory needs a positive length");

    void reset() noexcept
    {
        buffer.fill (0.0);
        write = 0;
    }

    void push (double x) noexcept
    {
        write = (write + 1 == N) ? 0 : write + 1;
        buffer[(std::size_t) write] = x;
        buffer[(std::size_t) (write + N)] = x;
    }

    /** window()[N - 1] is the newest sample, window()[N - 1 - k] the sample pushed k pushes ago. */
    [[nodiscard]] const double* window() const noexcept { return buffer.data() + write + 1; }

private:
    std::array<double, (std::size_t) (2 * N)> buffer {};
    int write = 0;
};

/** Linear-phase polyphase interpolator for true-peak estimation (ITU-R BS.1770-4, Annex 2).

    Prototype: Kaiser-windowed sinc at L x fs with its cutoff at the input Nyquist frequency, half-length
    8 input samples, beta = 6, each polyphase branch normalised to unity DC gain:

        c_p[i] = sinc(d) w(d) / sum_i (...),   d = 7 - i + p / L,   i = 0..15 (oldest sample first)
        w(d)   = I0(beta sqrt(1 - (d / 8)^2)) / I0(beta)

    It is a Nyquist (L-th band) filter: the prototype vanishes at every multiple of L except the centre,
    so phase 0 reproduces the input samples exactly and only phases 1..L-1 are computed.
    16 taps per phase (the BS.1770-4 example filter has 12). Prototype response, for L = 2 and 4
    (computed from the coefficients, checked by the unit tests): flat within +-0.01 dB up to 0.38 fs,
    -0.10 dB at 0.40 fs, -0.38 dB at 0.42 fs, -6.02 dB at fs / 2; images attenuated by >= 38 dB above
    0.6 fs and >= 65 dB above 0.65 fs. Group delay: 8 input samples. Cost: 16 (L - 1) multiply-adds
    per input sample.

    For a sinusoid the 4x grid itself under-reads the peak by at most 20 log10(cos(pi f / (4 fs))):
    -0.26 dB at 15 kHz / 48 kHz, -0.31 dB at 15 kHz / 44.1 kHz, -0.69 dB at fs / 2 (the BS.1770-4
    figure). Fixed-size tables, no allocation. */
class TruePeakInterpolator
{
public:
    static constexpr int kTaps      = 16;         // per phase
    static constexpr int kMaxFactor = 4;
    static constexpr int kDelay     = kTaps / 2;  // input samples
    static constexpr double kKaiserBeta = 6.0;

    /** BS.1770-4 Annex 2 oversampling factor: 4 below 96 kHz, 2 below 192 kHz, 1 from 192 kHz. */
    [[nodiscard]] static int bs1770Factor (double sampleRate) noexcept
    {
        if (sampleRate < 96000.0)
            return 4;
        return sampleRate < 192000.0 ? 2 : 1;
    }

    TruePeakInterpolator() noexcept { prepare (4); }

    void prepare (int oversamplingFactor) noexcept
    {
        factorL = std::clamp (oversamplingFactor, 1, kMaxFactor);
        const double i0Beta = besselI0 (kKaiserBeta);
        for (auto& phase : coefficients)
            phase.fill (0.0);
        for (int p = 1; p < factorL; ++p)
        {
            auto& c = coefficients[(std::size_t) p];
            double sum = 0.0;
            for (int i = 0; i < kTaps; ++i)
            {
                const double d = (double) (kTaps / 2 - 1 - i) + (double) p / (double) factorL;
                const double r = d / (double) (kTaps / 2);
                const double window = besselI0 (kKaiserBeta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0Beta;
                const double x = kPi * d;
                c[(std::size_t) i] = std::sin (x) / x * window;
                sum += c[(std::size_t) i];
            }
            for (auto& v : c)
                v /= sum;
        }
    }

    [[nodiscard]] int factor() const noexcept { return factorL; }

    /** history: the last kTaps input samples, oldest first (history[kTaps - 1] is the newest, at time n).
        Writes factor() values, out[p] = interpolated value at time n - kDelay + p / factor();
        out[0] = history[kTaps - 1 - kDelay] exactly. */
    void interpolate (const double* history, double* out) const noexcept
    {
        out[0] = history[kTaps - 1 - kDelay];
        for (int p = 1; p < factorL; ++p)
        {
            const auto& c = coefficients[(std::size_t) p];
            double acc = 0.0;
            for (int i = 0; i < kTaps; ++i)
                acc += c[(std::size_t) i] * history[i];
            out[p] = acc;
        }
    }

    /** Largest sum of |c_p[i]| over the phases: |interpolated value| <= l1Norm() * max |history|. */
    [[nodiscard]] double l1Norm() const noexcept
    {
        double worst = 1.0; // phase 0 is the sample itself
        for (int p = 1; p < factorL; ++p)
        {
            double s = 0.0;
            for (const double c : coefficients[(std::size_t) p])
                s += std::abs (c);
            worst = std::max (worst, s);
        }
        return worst;
    }

    /** Coefficient c_p[i] (phase p, tap i, oldest sample first); phase 0 is the identity. */
    [[nodiscard]] double coefficient (int phase, int tap) const noexcept
    {
        return coefficients[(std::size_t) std::clamp (phase, 0, kMaxFactor - 1)][(std::size_t) std::clamp (tap, 0, kTaps - 1)];
    }

private:
    std::array<std::array<double, kTaps>, kMaxFactor> coefficients {};
    int factorL = 4;
};

/** Streaming true-peak detector of one channel: sample history + interpolator, running maximum of
    the absolute oversampled values (plain BS.1770-4 reading, no refinement). The reading lags the input
    by TruePeakInterpolator::kDelay samples. */
class TruePeakChannel
{
public:
    void prepare (int oversamplingFactor) noexcept
    {
        interpolator.prepare (oversamplingFactor);
        bound = interpolator.l1Norm() * (1.0 + 1.0e-9); // margin far above the rounding of 16 products
        reset();
    }

    void reset() noexcept
    {
        history.reset();
        peak = 0.0;
        recent.fill (0.0);
        recentMax = 0.0;
        recentWrite = 0;
    }

    void push (double x) noexcept
    {
        history.push (x);
        // Running maximum of |x| over the interpolator's window (recomputed only when the largest value
        // leaves it). When even the largest value the window could interpolate to cannot exceed the
        // maximum read so far, the interpolation is skipped: the reading is exactly the same (v0.4.1).
        const double a = std::abs (x);
        const double leaving = recent[(std::size_t) recentWrite];
        recent[(std::size_t) recentWrite] = a;
        recentWrite = (recentWrite + 1) % TruePeakInterpolator::kTaps;
        if (a >= recentMax)
            recentMax = a;
        else if (leaving >= recentMax)
            recentMax = *std::max_element (recent.begin(), recent.end());
        if (bound * recentMax <= peak)
            return;
        std::array<double, TruePeakInterpolator::kMaxFactor> points {};
        interpolator.interpolate (history.window(), points.data());
        for (int p = 0; p < interpolator.factor(); ++p)
            peak = std::max (peak, std::abs (points[(std::size_t) p]));
    }

    /** Largest absolute oversampled value since reset (linear). */
    [[nodiscard]] double maxAbs() const noexcept { return peak; }

private:
    TruePeakInterpolator interpolator;
    SampleHistory<TruePeakInterpolator::kTaps> history;
    double peak = 0.0, bound = 2.0;
    std::array<double, TruePeakInterpolator::kTaps> recent {};
    double recentMax = 0.0;
    int recentWrite = 0;
};

} // namespace zygote::dsp

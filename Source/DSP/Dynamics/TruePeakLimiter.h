#pragma once

#include "DSP/Core/DelayLine.h"
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/OnePole.h"
#include "DSP/Meters/TruePeak.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace zygote::dsp
{
/** Oversampled true-peak lookahead limiter (linked gain, up to two channels).

    Detector, per channel and per input sample interval [t, t + 1]:
      - 4x oversampled stream from TruePeakInterpolator (16 taps per phase, the meter's filter), at every
        sample rate. (The meter follows the BS.1770-4 factor rule, 2x / 1x from 96 / 192 kHz; the limiter
        keeps 4x there so it also catches inter-sample peaks near fs / 4 at those rates. Its 4x grid
        contains the 2x and 1x grids of the meter.)
      - estimate = max of |samples|, |interpolated points| and, around every local maximum of the
        oversampled stream, the vertex of the parabola through the three points (always >= the grid
        maximum, so the meter, which reads the plain grid, never reads more than the detector).
      - near-Nyquist guard (on by default): the interpolator is exact up to 0.38 fs and cannot represent
        content between about 0.40 fs and fs / 2. A 25-tap Kaiser bell modulated to fs / 2 (beta 10,
        |M| = 1 at fs / 2, 0.32 at 0.44 fs, 0.025 at 0.40 fs, <= -77 dB below 0.36 fs) dominates the
        interpolation error |e_p(f)|; the RMS of its output over 33 samples, times kGuardSigmas = 3 and
        weighted by sin(pi tau) (tau = fractional position: 0 on the samples, which are exact, 1 halfway),
        is added to every interpolated point and vertex. Without it, white noise and a naive square wave
        overshoot a 32x reference reconstruction by +0.61 / +0.13 dB (48 kHz, unit tests); with it they
        stay below the ceiling, at the price of extra reduction for strong tones near fs / 2 (measured at
        48 kHz: +0.09 dB at 0.36 fs, +0.34 dB at 0.40 fs, +1.38 dB at 0.42 fs, +3.35 dB at 0.44 fs).
        Content below 0.36 fs is essentially unaffected.
    Gain: reduction r = max(0, 20 log10(estimate / ceiling)) dB, maximum over channels; a sliding maximum
    over 2 x 8 samples then HoldAverage over W = round(1.5 ms fs): the full reduction is in place for the
    16 samples that carry the interpolation of the peak interval when they reach the output (the gain is
    flat over the interpolation span). Exponential release (one-pole time constant in the dB domain),
    never below the hold-average curve, snapped to exactly 0 below 1e-4 dB.
    Audio: delayed by latencySamples() = 28 + W + 8 (28 = guard FIR delay 12 + RMS half-window 16):
    102 / 108 / 180 / 324 samples at 44.1 / 48 / 96 / 192 kHz. While the reduction is 0 the delayed
    input passes bit-exactly. Non-finite input samples are treated as 0.

    prepare() allocates the delay lines; process() never allocates, locks or blocks. Deterministic.
    Cost per channel and sample: about 48 (interpolator) + 25 (guard FIR) + ~40 (peak search) operations,
    plus O(1) for the gain path. */
class TruePeakLimiter
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kFactor = 4;
    static constexpr int kGuardTaps = 25;
    static constexpr int kGuardHalf = kGuardTaps / 2;
    static constexpr double kGuardBeta = 10.0;
    static constexpr int kRmsHalf = 16;
    static constexpr int kRmsWindow = 2 * kRmsHalf + 1;
    static constexpr int kSidechainDelay = kGuardHalf + kRmsHalf;       // 28 samples
    static constexpr int kSpan = TruePeakInterpolator::kDelay;          // 8: half the interpolation span
    static constexpr int kHistory = kSidechainDelay + kSpan;            // 36 samples of input history
    static constexpr double kGuardSigmas = 3.0;
    static constexpr double kLookaheadSeconds = 0.0015;
    static constexpr double kSnapDb = 1.0e-4;
    static constexpr double kDefaultCeilingDb = -1.0;
    static constexpr double kDefaultReleaseMs = 80.0;

    TruePeakLimiter() noexcept
    {
        interpolator.prepare (kFactor);
        designGuard();
        for (int p = 0; p < kFactor; ++p)
            phaseWeight[(std::size_t) p] = std::sin (kPi * (double) p / (double) kFactor);
    }

    void prepare (double sampleRate, int maxChannels)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (maxChannels, 1, kMaxChannels);
        lookahead = std::max (1, (int) std::lround (kLookaheadSeconds * fs));
        latency = kSidechainDelay + lookahead + kSpan;
        for (auto& ch : state)
            ch.audio.prepare (latency);
        spanMax.prepare (2 * kSpan);
        spanMax.setWindow (2 * kSpan);
        hold.prepare (lookahead);
        hold.setWindow (lookahead);
        updateRelease();
        prepared = true;
        reset();
    }

    void reset() noexcept
    {
        for (auto& ch : state)
        {
            ch.history.reset();
            ch.squares.fill (0.0);
            ch.squareSum = 0.0;
            ch.squareWrite = 0;
            ch.lastPoint = 0.0;
            ch.audio.reset();
        }
        spanMax.reset();
        hold.reset();
        gr = 0.0;
    }

    [[nodiscard]] int latencySamples() const noexcept { return latency; }

    /** Ceiling in dBTP, -20..0 (default -1). */
    void setCeilingDb (double db) noexcept
    {
        ceilingDb = std::clamp (db, -20.0, 0.0);
        ceilingLinear = dbToAmplitude (ceilingDb);
    }

    /** Release time constant in ms, 1..5000 (default 80). */
    void setReleaseMs (double ms) noexcept
    {
        releaseMs = std::clamp (ms, 1.0, 5000.0);
        updateRelease();
    }

    /** Near-Nyquist guard (default on): see the class comment. Off = transparent for tones up to fs / 2,
        guaranteed only against the 4x grid of the meter. */
    void setNearNyquistGuard (bool enabled) noexcept { guardSigmas = enabled ? kGuardSigmas : 0.0; }

    [[nodiscard]] double getCeilingDb() const noexcept { return ceilingDb; }
    [[nodiscard]] double getReleaseMs() const noexcept { return releaseMs; }
    [[nodiscard]] bool getNearNyquistGuard() const noexcept { return guardSigmas > 0.0; }

    /** Limits one frame in place (frame[c] for c < numChannels; missing prepared channels run on 0;
        channels beyond the prepared count are left untouched). */
    void process (double* frame, int numChannels) noexcept
    {
        if (! prepared)
            return;
        double estimate = 0.0;
        for (int c = 0; c < channels; ++c)
        {
            auto& ch = state[(std::size_t) c];
            const double x = (c < numChannels) ? sanitise (frame[c]) : 0.0;
            ch.history.push (x);
            ch.audio.push (x);
            estimate = std::max (estimate, detect (ch));
        }

        const double demand = estimate > ceilingLinear ? 20.0 * std::log10 (estimate / ceilingLinear) : 0.0;
        double h = hold.process (spanMax.process (demand));
        if (h < 1.0e-12)
            h = 0.0;
        gr = std::max (h, h + releaseCoefficient * (gr - h));
        if (h == 0.0 && gr < kSnapDb)
            gr = 0.0;

        const double g = gr > 0.0 ? dbToAmplitude (-gr) : 1.0;
        for (int c = 0; c < std::min (numChannels, channels); ++c)
        {
            const double delayed = state[(std::size_t) c].audio.read (latency);
            frame[c] = gr > 0.0 ? delayed * g : delayed;
        }
    }

    /** Gain reduction (dB, >= 0) applied to the frame just processed. */
    [[nodiscard]] double gainReductionDb() const noexcept { return gr; }

private:
    struct Channel
    {
        SampleHistory<kHistory> history;
        std::array<double, kRmsWindow> squares {};
        double squareSum = 0.0;
        int squareWrite = 0;
        double lastPoint = 0.0;
        DelayLine audio;
    };

    void designGuard() noexcept
    {
        const double i0Beta = besselI0 (kGuardBeta);
        double sum = 0.0;
        for (int k = -kGuardHalf; k <= kGuardHalf; ++k)
        {
            const double r = (double) k / (double) (kGuardHalf + 1);
            const double w = besselI0 (kGuardBeta * std::sqrt (1.0 - r * r)) / i0Beta;
            guard[(std::size_t) (k + kGuardHalf)] = w;
            sum += w;
        }
        for (int k = -kGuardHalf; k <= kGuardHalf; ++k)
        {
            auto& v = guard[(std::size_t) (k + kGuardHalf)];
            v = ((k & 1) != 0 ? -v : v) / sum; // modulated to fs / 2, |M(fs / 2)| = 1
        }
    }

    void updateRelease() noexcept { releaseCoefficient = onePoleCoefficient (releaseMs * 1.0e-3, fs); }

    /** True-peak estimate of the interval [t, t + 1], t = n - kSidechainDelay (n = newest sample). */
    double detect (Channel& ch) noexcept
    {
        const double* w = ch.history.window(); // w[kHistory - 1] = x[n]

        // Near-Nyquist guard: FIR output at time n - kGuardHalf, RMS over the 33 values centred on t.
        double m = 0.0;
        const double* g = w + (kHistory - kGuardTaps);
        for (int k = 0; k < kGuardTaps; ++k)
            m += guard[(std::size_t) k] * g[k];
        const double square = m * m;
        ch.squareSum += square - ch.squares[(std::size_t) ch.squareWrite];
        ch.squares[(std::size_t) ch.squareWrite] = square;
        if (++ch.squareWrite == kRmsWindow)
        {
            ch.squareWrite = 0;
            ch.squareSum = 0.0; // exact recomputation once per cycle: no drift
            for (const double v : ch.squares)
                ch.squareSum += v;
        }
        const double mu = guardSigmas > 0.0 ? guardSigmas * std::sqrt (std::max (0.0, ch.squareSum) / (double) kRmsWindow) : 0.0;

        // Oversampled stream around the interval: s[0] = last point of the previous interval,
        // s[1] = x[t] (exact), s[2..4] = x(t + p / 4) interpolated, s[5] = x[t + 1] (exact).
        // The interpolator window ends at x[t + 8] = x[n - 20] (index kHistory - 1 - 20).
        constexpr int windowNewest = kHistory - 1 - (kSidechainDelay - TruePeakInterpolator::kDelay);
        std::array<double, kFactor + 2> s {};
        interpolator.interpolate (w + (windowNewest - (TruePeakInterpolator::kTaps - 1)), s.data() + 1);
        s[0] = ch.lastPoint;
        s[kFactor + 1] = w[kHistory - 1 - (kSidechainDelay - 1)];
        ch.lastPoint = s[kFactor];

        double best = std::abs (s[1]);
        for (int p = 1; p < kFactor; ++p)
            best = std::max (best, std::abs (s[(std::size_t) (p + 1)]) + mu * phaseWeight[(std::size_t) p]);

        // Parabolic refinement around local maxima of the sign-normalised stream.
        for (int p = 0; p < kFactor; ++p)
        {
            const double b = s[(std::size_t) (p + 1)];
            if (b == 0.0)
                continue;
            const double sign = b > 0.0 ? 1.0 : -1.0;
            const double a = sign * s[(std::size_t) p], bb = std::abs (b), c = sign * s[(std::size_t) (p + 2)];
            const double den = a - 2.0 * bb + c;
            if (bb >= a && bb >= c && den < 0.0)
            {
                const double delta = 0.5 * (a - c) / den;
                double vertex = bb - 0.25 * (a - c) * delta;
                if (mu > 0.0)
                    vertex += mu * std::abs (std::sin (kPi * ((double) p + delta) / (double) kFactor));
                best = std::max (best, vertex);
            }
        }
        return best;
    }

    TruePeakInterpolator interpolator;
    std::array<double, kGuardTaps> guard {};
    std::array<double, kFactor> phaseWeight {};
    std::array<Channel, kMaxChannels> state {};
    SlidingMax spanMax;
    HoldAverage hold;

    double fs = 48000.0;
    int channels = 2, lookahead = 72, latency = kSidechainDelay + 72 + kSpan;
    bool prepared = false;
    double ceilingDb = kDefaultCeilingDb, ceilingLinear = dbToAmplitude (kDefaultCeilingDb);
    double releaseMs = kDefaultReleaseMs, releaseCoefficient = 0.0;
    double guardSigmas = kGuardSigmas;
    double gr = 0.0;
};

} // namespace zygote::dsp

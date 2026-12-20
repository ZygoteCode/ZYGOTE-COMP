#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Spectral/Svf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace zygote::dsp
{
/** Deterministic first- and second-formant tracker (linear prediction), used to tell vowels apart
    so that the distance engine can compare each vowel's spectral tilt with the talker's own
    typical tilt for that vowel (docs/DSP_MATHEMATICS.md section 12.8).

      - anti-alias: four cascaded TPT low-pass sections at 3.2 kHz (eighth-order Butterworth: -28 dB
        where the first alias folds back onto 3.2 kHz; two sections at 3.6 kHz let aliased upper
        harmonics hide the low formants of /u/ and /o/: unit test), then one sample
        every M = round(fs / 8000) on the global sample grid (block-size invariant);
      - every 10 ms: 25 ms Hamming window of the pre-emphasised (1 - 0.94 z^-1) decimated signal,
        autocorrelation (lags 0..10, lag window, 1e-9 white-noise floor), Levinson-Durbin to a
        10th-order predictor, envelope 1 / |A(e^jw)|^2 on 96 frequencies from 150 Hz to 3.2 kHz
        (precomputed cos/sin tables), local maxima with parabolic refinement:
        F1 = the lowest peak in 200 .. 1000 Hz within 20 dB of the strongest one there, F2 = the
        lowest such peak in max(F1 + 250, 700) .. 3000 Hz (the strongest peak was the first rule;
        for /u/ the pre-emphasised F2 outweighs F1 and was taken for it: unit test);
      - vowel cell: F1 in 5 bins (edges 400 / 480 / 620 / 780 Hz) x F2 in 5 bins (edges 1000 /
        1300 / 1700 / 2100 Hz), 25 cells; -1 while no formant pair was found. The cell only has to
        tell a talker's vowels apart consistently: with a high F0 the estimates are pulled towards
        the nearest harmonics (measured: F1 of /u/ +23 % at F0 = 180 Hz), and a vowel whose estimate
        straddles an edge simply learns two offsets.
    Formant frequencies move little with vocal effort (F1 rises by a few Hz per dB, Lienard & Di
    Benedetto 1999), unlike the formant amplitudes, so the cell is a vowel label that effort and
    distance leave alone. Fixed-size storage, no allocation; about 0.5 million operations per second. */
class FormantTracker
{
public:
    static constexpr int kOrder = 10;
    static constexpr int kMaxWindow = 256, kRing = 512, kGrid = 96;
    static constexpr int kF1Bins = 5, kF2Bins = 5, kCells = kF1Bins * kF2Bins;

    void prepare (double sampleRate) noexcept
    {
        decimation = std::max (1, (int) std::lround (sampleRate / 8000.0));
        fsd = sampleRate / decimation;
        window = std::min (kMaxWindow, (int) std::lround (0.025 * fsd));
        hop = std::max (1, (int) std::lround (0.010 * fsd));
        // Eighth-order Butterworth: four sections with the Q of each pole pair.
        constexpr double qs[4] = { 0.50979557910415917, 0.60134488693504528, 0.89997622313641570, 2.5629154477415059 };
        for (int k = 0; k < 4; ++k)
            lp[(std::size_t) k].setParameters (std::min (kCutoffHz, 0.4 * fsd), qs[k], sampleRate);
        for (int i = 0; i < window; ++i)
            hamming[(std::size_t) i] = 0.54 - 0.46 * std::cos (2.0 * kPi * i / (window - 1));
        for (int g = 0; g < kGrid; ++g)
        {
            const double f = 150.0 + (std::min (kCutoffHz, 0.4 * fsd) - 150.0) * g / (kGrid - 1);
            gridHz[(std::size_t) g] = f;
            for (int k = 0; k <= kOrder; ++k)
            {
                cosTable[(std::size_t) g][(std::size_t) k] = std::cos (2.0 * kPi * f * k / fsd);
                sinTable[(std::size_t) g][(std::size_t) k] = std::sin (2.0 * kPi * f * k / fsd);
            }
        }
        reset();
    }

    void reset() noexcept
    {
        ring.fill (0.0);
        write = filled = hopCount = 0;
        previous = 0.0;
        f1Hz = f2Hz = 0.0;
        cell = -1;
        for (auto& f : lp)
            f.reset();
    }

    /** Feeds one input sample; sampleIndex is the processor's global sample counter. */
    void push (double x, std::uint64_t sampleIndex) noexcept
    {
        double y = x;
        for (auto& f : lp)
            y = f.process (y).lp;
        if (sampleIndex % (std::uint64_t) decimation != 0)
            return;
        const double e = y - 0.94 * previous; // pre-emphasis on the decimated signal
        previous = y;
        ring[(std::size_t) write] = e;
        write = (write + 1) % kRing;
        filled = std::min (filled + 1, kRing);
        if (++hopCount >= hop)
        {
            hopCount = 0;
            if (filled >= window)
                analyse();
        }
    }

    [[nodiscard]] double f1() const noexcept { return f1Hz; }
    [[nodiscard]] double f2() const noexcept { return f2Hz; }
    /** Vowel cell 0 .. kCells - 1, or -1 when no formant pair is known. */
    [[nodiscard]] int vowelCell() const noexcept { return cell; }

    /** Cell of a formant pair (exposed for tests). */
    [[nodiscard]] static int cellOf (double f1, double f2) noexcept
    {
        static constexpr double f1Edges[] = { 400.0, 480.0, 620.0, 780.0 };
        static constexpr double f2Edges[] = { 1000.0, 1300.0, 1700.0, 2100.0 };
        int a = 0, b = 0;
        while (a < kF1Bins - 1 && f1 >= f1Edges[a])
            ++a;
        while (b < kF2Bins - 1 && f2 >= f2Edges[b])
            ++b;
        return a * kF2Bins + b;
    }

private:
    void analyse() noexcept
    {
        std::array<double, kMaxWindow> frame {};
        double energy = 0.0;
        for (int i = 0; i < window; ++i)
        {
            const double v = ring[(std::size_t) ((write - window + i + kRing) % kRing)] * hamming[(std::size_t) i];
            frame[(std::size_t) i] = v;
            energy += v * v;
        }
        if (energy < 1.0e-14 * window)
        {
            cell = -1;
            return;
        }

        // Autocorrelation with a mild lag window (bandwidth expansion) and a white-noise floor.
        std::array<double, kOrder + 1> r {};
        for (int k = 0; k <= kOrder; ++k)
        {
            double acc = 0.0;
            for (int i = k; i < window; ++i)
                acc += frame[(std::size_t) i] * frame[(std::size_t) (i - k)];
            const double lagWindow = std::exp (-0.5 * std::pow (2.0 * kPi * 40.0 * k / fsd, 2.0));
            r[(std::size_t) k] = acc * lagWindow;
        }
        r[0] *= 1.0 + 1.0e-9;

        // Levinson-Durbin.
        std::array<double, kOrder + 1> a {}, tmp {};
        a[0] = 1.0;
        double err = r[0];
        for (int i = 1; i <= kOrder; ++i)
        {
            double acc = r[(std::size_t) i];
            for (int j = 1; j < i; ++j)
                acc += a[(std::size_t) j] * r[(std::size_t) (i - j)];
            const double k = -acc / std::max (err, 1.0e-30);
            tmp = a;
            for (int j = 1; j < i; ++j)
                a[(std::size_t) j] = tmp[(std::size_t) j] + k * tmp[(std::size_t) (i - j)];
            a[(std::size_t) i] = k;
            err *= std::max (1.0 - k * k, 1.0e-9);
        }

        // Envelope on the grid (dB).
        std::array<double, kGrid> env {};
        for (int g = 0; g < kGrid; ++g)
        {
            double re = 0.0, im = 0.0;
            for (int k = 0; k <= kOrder; ++k)
            {
                re += a[(std::size_t) k] * cosTable[(std::size_t) g][(std::size_t) k];
                im -= a[(std::size_t) k] * sinTable[(std::size_t) g][(std::size_t) k];
            }
            env[(std::size_t) g] = -10.0 * std::log10 (std::max (re * re + im * im, 1.0e-30));
        }

        const double newF1 = lowestPeak (env, 200.0, 1000.0);
        const double newF2 = newF1 > 0.0 ? lowestPeak (env, std::max (newF1 + 250.0, 700.0), 3000.0) : 0.0;
        if (newF1 > 0.0 && newF2 > 0.0)
        {
            f1Hz = newF1;
            f2Hz = newF2;
            cell = cellOf (newF1, newF2);
        }
        else
        {
            cell = -1;
        }
    }

    /** Frequency of the lowest local maximum of the envelope in [lo, hi] that lies within 20 dB of
        the highest one in that range (0 if none). */
    [[nodiscard]] double lowestPeak (const std::array<double, kGrid>& env, double lo, double hi) const noexcept
    {
        double highest = -1.0e30;
        for (int g = 1; g < kGrid - 1; ++g)
        {
            const double f = gridHz[(std::size_t) g];
            if (f >= lo && f <= hi && env[(std::size_t) g] >= env[(std::size_t) (g - 1)] && env[(std::size_t) g] > env[(std::size_t) (g + 1)])
                highest = std::max (highest, env[(std::size_t) g]);
        }
        int best = -1;
        for (int g = 1; g < kGrid - 1 && best < 0; ++g)
        {
            const double f = gridHz[(std::size_t) g];
            if (f >= lo && f <= hi && env[(std::size_t) g] >= env[(std::size_t) (g - 1)] && env[(std::size_t) g] > env[(std::size_t) (g + 1)]
                && env[(std::size_t) g] >= highest - 20.0)
                best = g;
        }
        if (best < 0)
            return 0.0;
        const double y0 = env[(std::size_t) (best - 1)], y1 = env[(std::size_t) best], y2 = env[(std::size_t) (best + 1)];
        const double den = y0 - 2.0 * y1 + y2;
        const double shift = den < -1.0e-12 ? std::clamp (0.5 * (y0 - y2) / den, -0.5, 0.5) : 0.0;
        const double step = gridHz[1] - gridHz[0];
        return gridHz[(std::size_t) best] + shift * step;
    }

    static constexpr double kCutoffHz = 3200.0;
    std::array<Svf, 4> lp {};
    std::array<double, kRing> ring {};
    std::array<double, kMaxWindow> hamming {};
    std::array<double, kGrid> gridHz {};
    std::array<std::array<double, kOrder + 1>, kGrid> cosTable {}, sinTable {};
    int decimation = 6, window = 200, hop = 80;
    double fsd = 8000.0;
    int write = 0, filled = 0, hopCount = 0;
    double previous = 0.0;
    double f1Hz = 0.0, f2Hz = 0.0;
    int cell = -1;
};

} // namespace zygote::dsp

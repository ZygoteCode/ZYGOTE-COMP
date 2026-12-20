#pragma once

#include "DSP/Spectral/Svf.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace zygote::dsp
{
/** Deterministic fundamental-frequency and periodicity tracker: YIN (de Cheveigné & Kawahara,
    JASA 2002) on a decimated copy of the input.

      - anti-alias: two cascaded TPT low-pass sections at 900 Hz (Butterworth Q), then one sample
        every M = round(fs / 8000) on the global sample grid (block-size invariant);
      - every 10 ms: difference function d(tau) over a 25 ms window for lags of 1 ms .. 1/55 s,
        cumulative-mean normalisation d'(tau), the first lag below 0.15 followed down to its local
        minimum (else the global minimum), parabolic interpolation;
      - outputs, held between analyses: f0 (Hz), periodicity 1 - d'(tau*) in [0, 1] (about 1 for a
        clean voiced vowel, near 0 for noise, breaths and fricatives).
    Range 55 Hz .. 1 kHz (speech and most singing). Fixed-size storage, no allocation; about
    3 million multiply-adds per second. */
class PitchTracker
{
public:
    static constexpr int kMaxWindow = 256, kMaxLag = 256, kRing = 512;

    void prepare (double sampleRate) noexcept
    {
        decimation = std::max (1, (int) std::lround (sampleRate / 8000.0));
        fsd = sampleRate / decimation;
        window = std::min (kMaxWindow, (int) std::lround (0.025 * fsd));
        lagMax = std::min (kMaxLag - 2, (int) std::lround (fsd / 55.0));
        lagMin = std::max (2, (int) std::lround (fsd / 1000.0));
        hop = std::max (1, (int) std::lround (0.010 * fsd));
        lp1.setParameters (900.0, 0.70710678118654752440, sampleRate);
        lp2.setParameters (900.0, 0.70710678118654752440, sampleRate);
        reset();
    }

    void reset() noexcept
    {
        ring.fill (0.0);
        write = filled = hopCount = 0;
        f0Hz = 0.0;
        periodicityValue = 0.0;
        lp1.reset();
        lp2.reset();
    }

    /** Feeds one input sample; sampleIndex is the processor's global sample counter. */
    void push (double x, std::uint64_t sampleIndex) noexcept
    {
        const double y = lp2.process (lp1.process (x).lp).lp;
        if (sampleIndex % (std::uint64_t) decimation != 0)
            return;
        ring[(std::size_t) write] = y;
        write = (write + 1) % kRing;
        filled = std::min (filled + 1, kRing);
        if (++hopCount >= hop)
        {
            hopCount = 0;
            if (filled >= window + lagMax + 1)
                analyse();
        }
    }

    [[nodiscard]] double f0() const noexcept { return f0Hz; }
    [[nodiscard]] double periodicity() const noexcept { return periodicityValue; }

private:
    void analyse() noexcept
    {
        // Frame: the latest window + lagMax + 1 decimated samples, oldest first.
        const int n = window + lagMax + 1;
        std::array<double, kRing> frame {};
        double energy = 0.0;
        for (int i = 0; i < n; ++i)
        {
            frame[(std::size_t) i] = ring[(std::size_t) ((write - n + i + kRing) % kRing)];
            if (i < window)
                energy += frame[(std::size_t) i] * frame[(std::size_t) i];
        }
        if (energy < 1.0e-12 * window)
        {
            periodicityValue = 0.0;
            return;
        }

        std::array<double, kMaxLag> dPrime {};
        dPrime[0] = 1.0;
        double running = 0.0;
        for (int tau = 1; tau <= lagMax; ++tau)
        {
            double d = 0.0;
            for (int j = 0; j < window; ++j)
            {
                const double e = frame[(std::size_t) j] - frame[(std::size_t) (j + tau)];
                d += e * e;
            }
            running += d;
            dPrime[(std::size_t) tau] = (running > 0.0) ? d * tau / running : 1.0;
        }

        int best = -1;
        for (int tau = lagMin; tau < lagMax; ++tau)
            if (dPrime[(std::size_t) tau] < kThreshold)
            {
                while (tau + 1 < lagMax && dPrime[(std::size_t) (tau + 1)] < dPrime[(std::size_t) tau])
                    ++tau;
                best = tau;
                break;
            }
        if (best < 0)
        {
            best = lagMin;
            for (int tau = lagMin + 1; tau < lagMax; ++tau)
                if (dPrime[(std::size_t) tau] < dPrime[(std::size_t) best])
                    best = tau;
        }

        // Parabolic interpolation of the minimum.
        double shift = 0.0;
        if (best > lagMin && best < lagMax - 1)
        {
            const double a = dPrime[(std::size_t) (best - 1)], b = dPrime[(std::size_t) best], c = dPrime[(std::size_t) (best + 1)];
            const double den = a - 2.0 * b + c;
            if (den > 1.0e-12)
                shift = std::clamp (0.5 * (a - c) / den, -0.5, 0.5);
        }
        periodicityValue = std::clamp (1.0 - dPrime[(std::size_t) best], 0.0, 1.0);
        f0Hz = fsd / (best + shift);
    }

    static constexpr double kThreshold = 0.15;

    Svf lp1, lp2;
    std::array<double, kRing> ring {};
    int decimation = 6, window = 200, lagMax = 145, lagMin = 8, hop = 80;
    double fsd = 8000.0;
    int write = 0, filled = 0, hopCount = 0;
    double f0Hz = 0.0, periodicityValue = 0.0;
};

} // namespace zygote::dsp

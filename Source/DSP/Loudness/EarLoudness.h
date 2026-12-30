#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Meters/LoudnessMeter.h"
#include "DSP/Spectral/Fft.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace zygote::dsp
{
/** Short-term loudness as energy times spectral diversity, docs/DSP_MATHEMATICS.md section 18.1.

        l = -0.691 + 30 log10 ( sum_b E_b^(1/3) )
          = L_K + 20 log10 ( D ),    D = ( sum_b p_b^(1/3) )^(3/2),   p_b = E_b / sum E

    E_b: K-weighted power in eight bands three critical bands wide (edges 20 / 300 / 630 / 1080 / 1720 / 2700
    / 4400 / 7700 / 15500 Hz), L_K the K-weighted level a BS.1770 meter reads, D the effective number of
    bands that sound (the Hill number of order 1/3; its logarithm is the Renyi entropy of the spectrum).
    One band: D = 1 and l = L_K. The same power spread over more bands is louder, as the ear has it.

    - A gain of g dB moves l by exactly g dB (every E_b is multiplied by the same number), so a gain computed
      from l never depends on where the input knob stands.
    - Why not L_K alone: on the phrases of 31 real takes the K-weighted level differs from a Zwicker loudness
      model (after ISO 532-1, 70 dB SPL) by 1.18 dB rms inside one take, this measure by 0.41 dB. Eight wide
      bands do better than the 24 critical ones (0.68 dB): a wide band stands for the spread of excitation.

    Both channels go through one complex transform (L + iR): |Z[k]|^2 + |Z[N-k]|^2 = 2 (|L|^2 + |R|^2), the
    channel sum of BS.1770. Hann window of about 21 ms, evaluated when asked for (every 10 ms). prepare()
    allocates; push() and evaluate() do not. */
class EarLoudness
{
public:
    static constexpr int kBands = 8;
    static constexpr double kEdgesHz[kBands + 1] = { 20.0, 300.0, 630.0, 1080.0, 1720.0, 2700.0, 4400.0, 7700.0, 15500.0 };
    static constexpr double kSilenceDb = -120.0;

    void prepare (double sampleRate)
    {
        const double fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        size = fs < 64000.0 ? 1024 : (fs < 128000.0 ? 2048 : 4096);
        fft.prepare (size);
        ring.assign ((std::size_t) size, Fft::Complex {});
        work.assign ((std::size_t) size, Fft::Complex {});
        window.resize ((std::size_t) size);
        double sumSq = 0.0;
        for (int i = 0; i < size; ++i)
        {
            window[(std::size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * (i + 0.5) / size);
            sumSq += window[(std::size_t) i] * window[(std::size_t) i];
        }
        // Weight of |Z[k]|^2 + |Z[N-k]|^2 in band b: K-weighting at the bin, mean-square scaling.
        const auto k = kWeightingCoefficients (fs);
        firstBin.fill (size / 2);
        weight.assign ((std::size_t) (size / 2 + 1), 0.0);
        band.assign ((std::size_t) (size / 2 + 1), (std::uint8_t) 255);
        for (int i = 1; i < size / 2; ++i)
        {
            const double hz = i * fs / size;
            for (int b = 0; b < kBands; ++b)
                if (hz >= kEdgesHz[b] && hz < kEdgesHz[b + 1])
                    band[(std::size_t) i] = (std::uint8_t) b;
            weight[(std::size_t) i] = gainSquared (k.shelf, hz, fs) * gainSquared (k.highPass, hz, fs) / (size * sumSq);
        }
        for (int i = size / 2 - 1; i >= 1; --i)
            if (band[(std::size_t) i] < kBands)
                firstBin[band[(std::size_t) i]] = i;
        reset();
    }

    void reset() noexcept
    {
        std::fill (ring.begin(), ring.end(), Fft::Complex {});
        write = 0;
    }

    /** One sample of the signal (right = 0 for mono). */
    void push (double left, double right) noexcept
    {
        ring[(std::size_t) write] = Fft::Complex (left, right);
        write = (write + 1) & (size - 1);
    }

    /** Loudness (dB, on the LUFS scale for a sound that fills one band) of the last window. */
    [[nodiscard]] double evaluate() noexcept
    {
        for (int i = 0; i < size; ++i)
            work[(std::size_t) i] = ring[(std::size_t) ((write + i) & (size - 1))] * window[(std::size_t) i];
        fft.forward (work.data());
        std::array<double, kBands> e {};
        for (int i = firstBin[0]; i < size / 2; ++i)
            if (const auto b = band[(std::size_t) i]; b < kBands)
                e[b] += weight[(std::size_t) i] * (std::norm (work[(std::size_t) i]) + std::norm (work[(std::size_t) (size - i)]));
        return fromBands (e);
    }

    /** The formula itself, from the band powers. */
    [[nodiscard]] static double fromBands (const std::array<double, kBands>& powers) noexcept
    {
        double s = 0.0;
        for (double p : powers)
            s += std::cbrt (std::max (p, 0.0));
        return s > 1.0e-6 ? std::max (kSilenceDb, -0.691 + 30.0 * std::log10 (s)) : kSilenceDb;
    }

    /** Delay between a sound and the window centred on it, in samples. */
    [[nodiscard]] int delaySamples() const noexcept { return size / 2; }

private:
    static double gainSquared (const BiquadCoefficients& c, double hz, double fs) noexcept
    {
        const double w = 2.0 * kPi * hz / fs;
        const std::complex<double> z = std::polar (1.0, -w), z2 = z * z;
        return std::norm ((c.b0 + c.b1 * z + c.b2 * z2) / (1.0 + c.a1 * z + c.a2 * z2));
    }

    Fft fft;
    std::vector<Fft::Complex> ring, work;
    std::vector<double> window, weight;
    std::vector<std::uint8_t> band;
    std::array<int, kBands> firstBin {};
    int size = 1024, write = 0;
};

} // namespace zygote::dsp

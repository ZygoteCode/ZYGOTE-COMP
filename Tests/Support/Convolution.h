#pragma once

#include "DSP/Spectral/Fft.h"

#include <algorithm>
#include <complex>
#include <vector>

namespace zygote::test
{
/** Linear convolution by uniformly partitioned overlap-add FFT convolution (block 2048, FFT 4096),
    truncated to the length of x. */
inline std::vector<double> convolve (const std::vector<double>& x, const std::vector<double>& h)
{
    constexpr std::size_t kBlock = 2048, kSize = 4096, kBins = kSize / 2 + 1;
    zygote::dsp::Fft fft;
    fft.prepare ((int) kSize);
    const std::size_t parts = (h.size() + kBlock - 1) / kBlock;
    const std::size_t blocks = (x.size() + kBlock - 1) / kBlock;
    std::vector<std::complex<double>> hSpectra (parts * kBins), xSpectra (blocks * kBins), sum (kBins);
    std::vector<double> frame (kSize);
    const auto spectrumOf = [&] (const std::vector<double>& v, std::size_t offset, std::complex<double>* out)
    {
        std::fill (frame.begin(), frame.end(), 0.0);
        for (std::size_t i = 0; i < kBlock && offset + i < v.size(); ++i)
            frame[i] = v[offset + i];
        fft.forwardReal (frame.data(), out);
    };
    for (std::size_t p = 0; p < parts; ++p)
        spectrumOf (h, p * kBlock, &hSpectra[p * kBins]);
    for (std::size_t b = 0; b < blocks; ++b)
        spectrumOf (x, b * kBlock, &xSpectra[b * kBins]);

    std::vector<double> y ((blocks + parts + 1) * kBlock, 0.0);
    for (std::size_t m = 0; m + 1 < blocks + parts; ++m)
    {
        std::fill (sum.begin(), sum.end(), std::complex<double> {});
        for (std::size_t p = 0; p < parts && p <= m; ++p)
        {
            if (m - p >= blocks)
                continue;
            const std::complex<double>* xs = &xSpectra[(m - p) * kBins];
            const std::complex<double>* hs = &hSpectra[p * kBins];
            for (std::size_t k = 0; k < kBins; ++k)
                sum[k] += xs[k] * hs[k];
        }
        fft.inverseReal (sum.data(), frame.data());
        for (std::size_t i = 0; i < kSize; ++i)
            y[m * kBlock + i] += frame[i];
    }
    y.resize (x.size());
    return y;
}

} // namespace zygote::test

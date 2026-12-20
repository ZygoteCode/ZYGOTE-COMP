#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Meters/LoudnessMeter.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::dsp
{
/** Loudness-target gain, docs/DSP_MATHEMATICS.md section 16.

    Measures the BS.1770-4 loudness of the signal *before* the target gain (K-weighting, channel
    sum, 400 ms blocks every 100 ms, absolute gate -70 LUFS, relative gate -10 LU) on a sliding,
    exponentially forgetting window (tau 20 s, histogram of 0.1 LU bins that stores counts and
    energies), so the gain aims at what a platform's integrated measurement reads while still
    following a programme whose level changes. (A first version averaged the K-weighted power over
    "active speech" only; it read 0.8-0.9 LU away from BS.1770 because the standard's gating keeps
    quieter blocks that the activity gate dropped: measured on the labelled corpus.)

      gain* = clamp(target - L_sliding, -24, +24) dB, reached at most 3 dB/s up and 6 dB/s down,
      only while the voice is active (the gain holds in pauses and breaths, so the room noise does
      not swell); it starts moving after 2 s of gated blocks.

    Open loop: a true-peak limiter after the gain can lower the final loudness when the target
    needs heavy limiting (documented limit). Fixed storage, nothing allocated after prepare(). */
class LoudnessTarget
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr double kTauSeconds = 20.0;
    static constexpr double kMinLufs = -70.0, kMaxLufs = 10.0, kBinLu = 0.1;
    static constexpr int kBins = 800;
    static constexpr int kWarmupBlocks = 20;
    static constexpr double kMaxBoostDb = 24.0, kMaxCutDb = 24.0, kSlewUpDbS = 3.0, kSlewDownDbS = 6.0;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        subBlockLength = std::max (1, (int) std::lround (0.1 * fs));
        forget = std::exp (-0.1 / kTauSeconds);
        slewUp = kSlewUpDbS / fs;
        slewDown = kSlewDownDbS / fs;
        for (auto& k : weighting)
            k.prepare (fs);
        reset();
    }

    void reset() noexcept
    {
        for (auto& k : weighting)
            k.reset();
        counts.fill (0.0);
        energies.fill (0.0);
        subBlocks.fill (0.0);
        subSum = 0.0;
        subCount = subFilled = subWrite = 0;
        gatedBlocks = 0;
        loudness = kUndefined;
        gainDb = 0.0;
    }

    /** One sample frame of the signal before the gain; returns the gain to apply (dB).
        targetLufs: NaN = off (the gain returns to 0 dB). active: the voice is active. */
    double process (const double* frame, int numChannels, double targetLufs, bool active) noexcept
    {
        double z = 0.0;
        for (int c = 0; c < std::min (numChannels, kMaxChannels); ++c)
        {
            const double k = weighting[(std::size_t) c].process (frame[c]);
            z += k * k;
        }
        subSum += z;
        if (++subCount >= subBlockLength)
            completeSubBlock();

        const bool on = std::isfinite (targetLufs);
        if (! on)
            gainDb += std::clamp (-gainDb, -slewDown, slewUp);
        else if (active && gatedBlocks >= kWarmupBlocks && std::isfinite (loudness))
            gainDb += std::clamp (std::clamp (targetLufs - loudness, -kMaxCutDb, kMaxBoostDb) - gainDb, -slewDown, slewUp);
        return gainDb;
    }

    [[nodiscard]] double gainDbValue() const noexcept { return gainDb; }
    /** Sliding gated loudness of the signal before the gain (NaN until measured). */
    [[nodiscard]] double measuredLufs() const noexcept { return loudness; }

private:
    static constexpr double kUndefined = std::numeric_limits<double>::quiet_NaN();

    void completeSubBlock() noexcept
    {
        subBlocks[(std::size_t) subWrite] = subSum / (double) subCount;
        subWrite = (subWrite + 1) % 4;
        subFilled = std::min (subFilled + 1, 4);
        subSum = 0.0;
        subCount = 0;
        if (subFilled < 4)
            return;

        // Forget, then add the newest 400 ms block.
        for (int b = 0; b < kBins; ++b)
        {
            counts[(std::size_t) b] *= forget;
            energies[(std::size_t) b] *= forget;
        }
        const double e = 0.25 * (subBlocks[0] + subBlocks[1] + subBlocks[2] + subBlocks[3]);
        const double l = (e > 0.0) ? -0.691 + 10.0 * std::log10 (e) : -200.0;
        if (l >= kMinLufs)
        {
            const int b = std::clamp ((int) ((l - kMinLufs) / kBinLu), 0, kBins - 1);
            counts[(std::size_t) b] += 1.0;
            energies[(std::size_t) b] += e;
            ++gatedBlocks;
        }

        // Relative gate on the absolute-gated blocks, then the mean energy above it.
        double n = 0.0, sum = 0.0;
        for (int b = 0; b < kBins; ++b)
        {
            n += counts[(std::size_t) b];
            sum += energies[(std::size_t) b];
        }
        if (n <= 1.0e-9 || sum <= 0.0)
            return;
        const double gate = -0.691 + 10.0 * std::log10 (sum / n) - 10.0;
        const int first = std::clamp ((int) std::ceil ((gate - kMinLufs) / kBinLu), 0, kBins);
        double n2 = 0.0, sum2 = 0.0;
        for (int b = first; b < kBins; ++b)
        {
            n2 += counts[(std::size_t) b];
            sum2 += energies[(std::size_t) b];
        }
        if (n2 > 1.0e-9 && sum2 > 0.0)
            loudness = -0.691 + 10.0 * std::log10 (sum2 / n2);
    }

    double fs = 48000.0, forget = 1.0, slewUp = 0.0, slewDown = 0.0;
    int subBlockLength = 4800;
    std::array<KWeightingFilter, kMaxChannels> weighting {};
    std::array<double, kBins> counts {}, energies {};
    std::array<double, 4> subBlocks {};
    double subSum = 0.0;
    int subCount = 0, subFilled = 0, subWrite = 0;
    long long gatedBlocks = 0;
    double loudness = kUndefined;
    double gainDb = 0.0;
};

} // namespace zygote::dsp

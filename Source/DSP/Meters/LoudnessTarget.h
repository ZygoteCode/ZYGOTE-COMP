#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Meters/LoudnessMeter.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::dsp
{
/** Sliding BS.1770-4 loudness: K-weighting, channel sum, 400 ms blocks every 100 ms, absolute gate
    -70 LUFS, relative gate -10 LU, on an exponentially forgetting window (tau 20 s) kept as a
    histogram of 0.1 LU bins that stores counts and energies. Fixed storage. */
class SlidingGatedLoudness
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr double kTauSeconds = 20.0;
    static constexpr double kMinLufs = -70.0, kMaxLufs = 10.0, kBinLu = 0.1;
    static constexpr int kBins = 800;

    void prepare (double sampleRate, double tauSeconds = kTauSeconds) noexcept
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        subBlockLength = std::max (1, (int) std::lround (0.1 * fs));
        forget = std::exp (-0.1 / tauSeconds);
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
        loudness = std::numeric_limits<double>::quiet_NaN();
    }

    /** One sample frame. Returns true when a 400 ms block was completed with this frame. */
    bool push (const double* frame, int numChannels) noexcept
    {
        double z = 0.0;
        for (int c = 0; c < std::min (numChannels, kMaxChannels); ++c)
        {
            const double k = weighting[(std::size_t) c].process (frame[c]);
            z += k * k;
        }
        last = z;
        subSum += z;
        if (++subCount >= subBlockLength)
            return completeSubBlock();
        return false;
    }

    /** Gated loudness of the window (NaN until measured). */
    [[nodiscard]] double lufs() const noexcept { return loudness; }
    [[nodiscard]] long long numGatedBlocks() const noexcept { return gatedBlocks; }
    /** K-weighted power of the last frame, summed over the channels. */
    [[nodiscard]] double lastPower() const noexcept { return last; }

private:
    bool completeSubBlock() noexcept
    {
        subBlocks[(std::size_t) subWrite] = subSum / (double) subCount;
        subWrite = (subWrite + 1) % 4;
        subFilled = std::min (subFilled + 1, 4);
        subSum = 0.0;
        subCount = 0;
        if (subFilled < 4)
            return false;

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
            return true;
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
        return true;
    }

    double fs = 48000.0, forget = 1.0;
    int subBlockLength = 4800;
    std::array<KWeightingFilter, kMaxChannels> weighting {};
    std::array<double, kBins> counts {}, energies {};
    std::array<double, 4> subBlocks {};
    double subSum = 0.0;
    int subCount = 0, subFilled = 0, subWrite = 0;
    long long gatedBlocks = 0;
    double loudness = std::numeric_limits<double>::quiet_NaN();
    double last = 0.0;
};

/** Loudness-target gain, docs/DSP_MATHEMATICS.md section 16.

    Measures the sliding BS.1770 loudness L_pre of the signal *before* the target gain, so the
    gain aims at what a platform's integrated measurement reads while still following a programme
    whose level changes. (A first version averaged the K-weighted power over "active speech" only;
    it read 0.8-0.9 LU away from BS.1770 because the standard's gating keeps quieter blocks that the
    activity gate dropped: measured on the labelled corpus.)

      gain* = clamp(target - L_pre + D, -24, +24) dB, reached at most 3 dB/s up and 6 dB/s down,
      only while the voice is active (the gain holds in pauses and breaths, so the room noise does
      not swell); it starts moving after 2 s of gated blocks.

    D (v0.4, section 16.4) closes the loop around the true-peak limiter that follows the gain: the
    sliding loudness is measured on a short window (tau 3 s) on the gained signal entering the
    limiter (L_in) and on the delivered signal leaving it (L_out); D = clamp(L_in - L_out, 0, 4) dB
    is the loudness the limiter takes away at the present gain, given back to the gain. (The 20 s
    window of L_pre remembered the heavy limiting of the first seconds, when the open-loop gain is
    still high, and kept the gain up: measured, +0.6 LU over the target on singing.) Without
    limiting (or with the limiter off) D = 0 and the gain is exactly the open-loop one; v0.3 read up
    to 1.1 LU below -14 LUFS. Fixed storage, nothing allocated after prepare(). */
class LoudnessTarget
{
public:
    static constexpr int kMaxChannels = SlidingGatedLoudness::kMaxChannels;
    static constexpr int kWarmupBlocks = 20;
    static constexpr double kMaxBoostDb = 24.0, kMaxCutDb = 24.0, kSlewUpDbS = 3.0, kSlewDownDbS = 6.0;
    static constexpr double kMaxLimiterLossDb = 4.0, kLimiterTauSeconds = 3.0;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        slewUp = kSlewUpDbS / fs;
        slewDown = kSlewDownDbS / fs;
        pre.prepare (fs);
        limiterIn.prepare (fs, kLimiterTauSeconds);
        limiterOut.prepare (fs, kLimiterTauSeconds);
        reset();
    }

    void reset() noexcept
    {
        pre.reset();
        resetLoop();
        gainDb = 0.0;
        idle = false;
    }

    /** Starts afresh from a gain (the one smart loudness leaves when it is switched off). */
    void start (double db) noexcept
    {
        reset();
        gainDb = std::clamp (db, -kMaxCutDb, kMaxBoostDb);
    }

    /** Another gain is in use (a take that was read): this one would go on from there. */
    void follow (double db) noexcept { gainDb = std::clamp (db, -kMaxCutDb, kMaxBoostDb); }

    /** One sample frame of the signal before the gain; returns the gain to apply (dB).
        targetLufs: NaN = off (the gain returns to 0 dB). active: the voice is active. */
    double process (const double* frame, int numChannels, double targetLufs, bool active) noexcept
    {
        // Off and at 0 dB: nothing to measure for (v0.4.1). The window starts afresh when the target is
        // switched on; while it stays off, or on from the start, the result is exactly as before.
        if (! std::isfinite (targetLufs) && gainDb == 0.0)
        {
            idle = true;
            return 0.0;
        }
        if (idle)
        {
            pre.reset();
            idle = false;
        }
        pre.push (frame, numChannels);
        const double loudness = pre.lufs();
        const bool on = std::isfinite (targetLufs);
        if (! on)
            gainDb += std::clamp (-gainDb, -slewDown, slewUp);
        else if (active && pre.numGatedBlocks() >= kWarmupBlocks && std::isfinite (loudness))
            gainDb += std::clamp (std::clamp (targetLufs - loudness + limiterLossDb, -kMaxCutDb, kMaxBoostDb) - gainDb, -slewDown, slewUp);
        return gainDb;
    }

    /** One sample frame around the true-peak limiter that follows the gain: `gained` enters it,
        `delivered` leaves it. Call only while the target and the limiter are both on; otherwise
        call resetLoop() (the loss estimate returns to 0 dB at once). */
    void observeLimiter (const double* gained, const double* delivered, int numChannels) noexcept
    {
        limiterIn.push (gained, numChannels);
        if (limiterOut.push (delivered, numChannels) && limiterOut.numGatedBlocks() >= kWarmupBlocks)
        {
            const double lin = limiterIn.lufs(), lout = limiterOut.lufs();
            if (std::isfinite (lin) && std::isfinite (lout))
                limiterLossDb = std::clamp (lin - lout, 0.0, kMaxLimiterLossDb);
        }
    }

    void resetLoop() noexcept
    {
        if (limiterIn.numGatedBlocks() > 0 || limiterOut.numGatedBlocks() > 0 || limiterLossDb != 0.0)
        {
            limiterIn.reset();
            limiterOut.reset();
        }
        limiterLossDb = 0.0;
    }

    [[nodiscard]] double gainDbValue() const noexcept { return gainDb; }
    /** Sliding gated loudness of the signal before the gain (NaN until measured). */
    [[nodiscard]] double measuredLufs() const noexcept { return pre.lufs(); }
    /** Loudness the true-peak limiter takes away, given back to the gain (dB). */
    [[nodiscard]] double limiterLossDbValue() const noexcept { return limiterLossDb; }

private:
    double fs = 48000.0, slewUp = 0.0, slewDown = 0.0;
    SlidingGatedLoudness pre, limiterIn, limiterOut;
    double limiterLossDb = 0.0;
    double gainDb = 0.0;
    bool idle = false;
};

} // namespace zygote::dsp

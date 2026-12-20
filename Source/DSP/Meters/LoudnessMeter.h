#pragma once

#include "DSP/Core/MathUtils.h"
#include "DSP/Meters/TruePeak.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace zygote::dsp
{
/** Normalised biquad coefficients (a0 = 1): H(z) = (b0 + b1 z^-1 + b2 z^-2) / (1 + a1 z^-1 + a2 z^-2). */
struct BiquadCoefficients
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

/** Biquad in transposed direct form II, double precision state. */
class Biquad
{
public:
    void setCoefficients (const BiquadCoefficients& c) noexcept { k = c; }
    void reset() noexcept { s1 = s2 = 0.0; }

    double process (double x) noexcept
    {
        const double y = k.b0 * x + s1;
        s1 = k.b1 * x - k.a1 * y + s2;
        s2 = k.b2 * x - k.a2 * y;
        return y;
    }

    [[nodiscard]] const BiquadCoefficients& coefficients() const noexcept { return k; }

private:
    BiquadCoefficients k;
    double s1 = 0.0, s2 = 0.0;
};

/** The two K-weighting stages of ITU-R BS.1770-4 (pre-filter high shelf, then RLB high-pass). */
struct KWeightingCoefficients
{
    BiquadCoefficients shelf, highPass;
};

/** K-weighting for any sample rate, designed from the analog prototype parameters used by libebur128
    (bilinear transform prewarped at each stage's f0):

      shelf:     f0 = 1681.974450955533 Hz, G = 3.999843853973347 dB, Q = 0.7071752369554196,
                 Vh = 10^(G/20), Vb = Vh^0.4996667741545416, K = tan(pi f0 / fs), a0 = 1 + K/Q + K^2,
                 b = (Vh + Vb K/Q + K^2, 2 (K^2 - Vh), Vh - Vb K/Q + K^2) / a0,
                 a = (2 (K^2 - 1), 1 - K/Q + K^2) / a0
      high-pass: f0 = 38.13547087602444 Hz, Q = 0.5003270373238773, b = (1, -2, 1),
                 a = (2 (K^2 - 1), 1 - K/Q + K^2) / (1 + K/Q + K^2)

    At 48 kHz this reproduces the coefficient table of BS.1770-4 (to about 1e-15). The responses at
    44.1, 96 and 192 kHz stay within 0.05 dB of the 48 kHz response up to 15 kHz. */
[[nodiscard]] inline KWeightingCoefficients kWeightingCoefficients (double sampleRate) noexcept
{
    KWeightingCoefficients c;
    {
        const double f0 = 1681.974450955533, gainDb = 3.999843853973347, q = 0.7071752369554196;
        const double kk = std::tan (kPi * f0 / sampleRate);
        const double vh = std::pow (10.0, gainDb / 20.0);
        const double vb = std::pow (vh, 0.4996667741545416);
        const double a0 = 1.0 + kk / q + kk * kk;
        c.shelf.b0 = (vh + vb * kk / q + kk * kk) / a0;
        c.shelf.b1 = 2.0 * (kk * kk - vh) / a0;
        c.shelf.b2 = (vh - vb * kk / q + kk * kk) / a0;
        c.shelf.a1 = 2.0 * (kk * kk - 1.0) / a0;
        c.shelf.a2 = (1.0 - kk / q + kk * kk) / a0;
    }
    {
        const double f0 = 38.13547087602444, q = 0.5003270373238773;
        const double kk = std::tan (kPi * f0 / sampleRate);
        const double den = 1.0 + kk / q + kk * kk;
        c.highPass.b0 = 1.0;
        c.highPass.b1 = -2.0;
        c.highPass.b2 = 1.0;
        c.highPass.a1 = 2.0 * (kk * kk - 1.0) / den;
        c.highPass.a2 = (1.0 - kk / q + kk * kk) / den;
    }
    return c;
}

/** K-weighting filter of one channel. */
class KWeightingFilter
{
public:
    void prepare (double sampleRate) noexcept
    {
        const auto c = kWeightingCoefficients (sampleRate);
        shelf.setCoefficients (c.shelf);
        highPass.setCoefficients (c.highPass);
        reset();
    }

    void reset() noexcept
    {
        shelf.reset();
        highPass.reset();
    }

    double process (double x) noexcept { return highPass.process (shelf.process (x)); }

private:
    Biquad shelf, highPass;
};

/** Programme loudness and true-peak meter after ITU-R BS.1770-4, EBU R128 (Tech 3341) and EBU Tech 3342.

      - K-weighted mean square per channel, channel weights 1.0 (up to two channels, L/R),
        loudness L = -0.691 + 10 log10(sum of the channel mean squares) [LUFS].
        A mono programme is metered as one channel: a mono file at -19 LUFS plays back on two
        loudspeakers like a stereo programme at -16 LUFS (AES TD1004), so mono deliverables are
        usually targeted 3 LU lower.
      - Energies are accumulated in exact sub-blocks of round(0.1 fs) samples. Every completed
        sub-block is one update (updateCount()): momentary = last 4 sub-blocks (400 ms), short-term =
        last 30 (3 s). Digital silence reads -120 LUFS (floor).
      - Integrated: the momentary energies are the 400 ms gating blocks with 75 % overlap; absolute gate
        -70 LUFS, relative gate -10 LU below the loudness of the absolute-gated blocks. Blocks go into
        a fixed histogram (0.01 LU bins from -70 to +30 LUFS, louder blocks in the top bin) that keeps
        the count and the exact energy sum of every bin, so the programme length is unbounded and the
        only approximation is the bin that contains the relative threshold, counted in proportion to
        the part of it above the threshold (error well below 0.01 LU).
      - Loudness range (EBU Tech 3342): one short-term value per update once 3 s have elapsed, absolute
        gate -70 LUFS, relative gate -20 LU below the power mean of the absolute-gated values,
        LRA = 95th - 10th percentile (ranks rounded as in Tech 3342), read from a second histogram
        (bin centres, error <= 0.01 LU).
      - True peak (BS.1770-4 Annex 2): TruePeakInterpolator with the Annex 2 factor rule (4x below
        96 kHz, 2x below 192 kHz, sample peak above), maximum over channels; the reading lags the input by
        8 samples and is never below the sample peak. Sample peak maximum as well.

    Histograms are scanned only at the 100 ms updates. prepare() allocates the two histograms; push()
    never allocates, locks or blocks. Non-finite input samples are metered as 0. Getters return NaN
    while their quantity is undefined (momentary before 400 ms, short-term before 3 s, integrated and
    range before a block passes the gates, peaks before the first sample). */
class LoudnessMeter
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kShortTermSubBlocks = 30;
    static constexpr int kMomentarySubBlocks = 4;
    static constexpr double kAbsoluteGateLufs = -70.0;
    static constexpr double kRelativeGateLu = -10.0;
    static constexpr double kLraRelativeGateLu = -20.0;
    static constexpr double kHistogramMinLufs = -70.0;
    static constexpr double kHistogramMaxLufs = 30.0;
    static constexpr double kHistogramBinLu = 0.01;
    static constexpr int kHistogramBins = 10000;
    static_assert (kHistogramBins == (int) ((kHistogramMaxLufs - kHistogramMinLufs) / kHistogramBinLu + 0.5),
                   "histogram bins must cover kHistogramMinLufs..kHistogramMaxLufs");

    LoudnessMeter() = default;

    void prepare (double sampleRate, int numChannels)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        channels = std::clamp (numChannels, 1, kMaxChannels);
        subBlockLength = std::max (1, (int) std::lround (0.1 * fs));
        const int factor = TruePeakInterpolator::bs1770Factor (fs);
        for (int c = 0; c < kMaxChannels; ++c)
        {
            kWeighting[(std::size_t) c].prepare (fs);
            truePeak[(std::size_t) c].prepare (factor);
        }
        gatingHistogram.prepare();
        rangeHistogram.prepare();
        prepared = true;
        reset();
    }

    void reset() noexcept
    {
        for (int c = 0; c < kMaxChannels; ++c)
        {
            kWeighting[(std::size_t) c].reset();
            truePeak[(std::size_t) c].reset();
        }
        subBlockSum = 0.0;
        subBlockCount = 0;
        subBlocks.fill (0.0);
        subBlockWrite = 0;
        subBlocksFilled = 0;
        gatingHistogram.reset();
        rangeHistogram.reset();
        momentary = shortTerm = integrated = range = kUndefined;
        samplePeak = 0.0;
        haveSamples = false;
        updates = 0;
    }

    /** Meters one sample frame (frame[c] for c < numChannels; missing prepared channels count as 0). */
    void push (const double* frame, int numChannels) noexcept
    {
        if (! prepared)
            return;
        double energy = 0.0;
        for (int c = 0; c < channels; ++c)
        {
            const double x = (c < numChannels) ? sanitise (frame[c]) : 0.0;
            const double z = kWeighting[(std::size_t) c].process (x);
            energy += z * z;
            truePeak[(std::size_t) c].push (x);
            samplePeak = std::max (samplePeak, std::abs (x));
        }
        haveSamples = true;
        subBlockSum += energy;
        if (++subBlockCount >= subBlockLength)
            completeSubBlock();
    }

    [[nodiscard]] double momentaryLufs() const noexcept { return momentary; }
    [[nodiscard]] double shortTermLufs() const noexcept { return shortTerm; }
    [[nodiscard]] double integratedLufs() const noexcept { return integrated; }
    [[nodiscard]] double loudnessRangeLu() const noexcept { return range; }

    [[nodiscard]] double truePeakMaxDbtp() const noexcept
    {
        if (! haveSamples)
            return kUndefined;
        double peak = samplePeak;
        for (int c = 0; c < channels; ++c)
            peak = std::max (peak, truePeak[(std::size_t) c].maxAbs());
        return amplitudeToDb (peak);
    }

    [[nodiscard]] double samplePeakMaxDbfs() const noexcept { return haveSamples ? amplitudeToDb (samplePeak) : kUndefined; }

    /** Number of completed 100 ms updates since reset. */
    [[nodiscard]] std::uint64_t updateCount() const noexcept { return updates; }

    [[nodiscard]] int subBlockSamples() const noexcept { return subBlockLength; }
    [[nodiscard]] int numChannels() const noexcept { return channels; }

private:
    static constexpr double kUndefined = std::numeric_limits<double>::quiet_NaN();

    /** -0.691 + 10 log10(energy) without floor (energy > 0). */
    [[nodiscard]] static double energyToLoudness (double energy) noexcept { return -0.691 + 10.0 * std::log10 (energy); }

    [[nodiscard]] static double energyToDisplayLufs (double energy) noexcept
    {
        return energy > 0.0 ? std::max (kFloorDb, energyToLoudness (energy)) : kFloorDb;
    }

    /** Fixed loudness histogram: count and exact energy sum per 0.01 LU bin. */
    struct Histogram
    {
        std::vector<std::uint64_t> counts;
        std::vector<double> energies;
        std::uint64_t totalCount = 0;
        double totalEnergy = 0.0;

        void prepare()
        {
            counts.assign ((std::size_t) kHistogramBins, 0);
            energies.assign ((std::size_t) kHistogramBins, 0.0);
            totalCount = 0;
            totalEnergy = 0.0;
        }

        void reset() noexcept
        {
            std::fill (counts.begin(), counts.end(), std::uint64_t { 0 });
            std::fill (energies.begin(), energies.end(), 0.0);
            totalCount = 0;
            totalEnergy = 0.0;
        }

        void add (double loudness, double energy) noexcept
        {
            const auto k = (std::size_t) binIndex (loudness);
            ++counts[k];
            energies[k] += energy;
            ++totalCount;
            totalEnergy += energy;
        }
    };

    [[nodiscard]] static int binIndex (double loudness) noexcept
    {
        const double position = std::floor ((loudness - kHistogramMinLufs) / kHistogramBinLu);
        if (! (position >= 0.0))
            return 0;
        return position >= (double) (kHistogramBins - 1) ? kHistogramBins - 1 : (int) position;
    }

    [[nodiscard]] static double binLower (int k) noexcept { return kHistogramMinLufs + kHistogramBinLu * (double) k; }

    void completeSubBlock() noexcept
    {
        const double energy = subBlockSum / (double) subBlockLength;
        subBlockSum = 0.0;
        subBlockCount = 0;
        subBlocks[(std::size_t) subBlockWrite] = energy;
        subBlockWrite = (subBlockWrite + 1) % kShortTermSubBlocks;
        subBlocksFilled = std::min (subBlocksFilled + 1, kShortTermSubBlocks);

        bool gatingChanged = false, rangeChanged = false;
        if (subBlocksFilled >= kMomentarySubBlocks)
        {
            const double e = meanOfLast (kMomentarySubBlocks);
            momentary = energyToDisplayLufs (e);
            if (e > 0.0)
            {
                const double l = energyToLoudness (e);
                if (l > kAbsoluteGateLufs)
                {
                    gatingHistogram.add (l, e);
                    gatingChanged = true;
                }
            }
        }
        if (subBlocksFilled >= kShortTermSubBlocks)
        {
            const double e = meanOfLast (kShortTermSubBlocks);
            shortTerm = energyToDisplayLufs (e);
            if (e > 0.0)
            {
                const double l = energyToLoudness (e);
                if (l > kAbsoluteGateLufs)
                {
                    rangeHistogram.add (l, e);
                    rangeChanged = true;
                }
            }
        }
        if (gatingChanged)
            updateIntegrated();
        if (rangeChanged)
            updateRange();
        ++updates;
    }

    [[nodiscard]] double meanOfLast (int count) const noexcept
    {
        double sum = 0.0;
        for (int i = 1; i <= count; ++i)
            sum += subBlocks[(std::size_t) ((subBlockWrite - i + kShortTermSubBlocks) % kShortTermSubBlocks)];
        return sum / (double) count;
    }

    void updateIntegrated() noexcept
    {
        const auto& h = gatingHistogram;
        if (h.totalCount == 0)
        {
            integrated = kUndefined;
            return;
        }
        const double threshold = energyToLoudness (h.totalEnergy / (double) h.totalCount) + kRelativeGateLu;
        int first = 0;
        double count = 0.0, energy = 0.0;
        if (threshold > kHistogramMinLufs)
        {
            const int kr = binIndex (threshold);
            // Blocks in the threshold bin: counted in proportion to the part of the bin above the gate.
            const double fraction = std::clamp ((binLower (kr + 1) - threshold) / kHistogramBinLu, 0.0, 1.0);
            count += fraction * (double) h.counts[(std::size_t) kr];
            energy += fraction * h.energies[(std::size_t) kr];
            first = kr + 1;
        }
        for (int k = first; k < kHistogramBins; ++k)
        {
            count += (double) h.counts[(std::size_t) k];
            energy += h.energies[(std::size_t) k];
        }
        integrated = (count > 0.0 && energy > 0.0) ? energyToLoudness (energy / count) : kUndefined;
    }

    void updateRange() noexcept
    {
        const auto& h = rangeHistogram;
        if (h.totalCount == 0)
        {
            range = kUndefined;
            return;
        }
        const double threshold = energyToLoudness (h.totalEnergy / (double) h.totalCount) + kLraRelativeGateLu;
        int first = 0;
        if (threshold > kHistogramMinLufs)
        {
            const int kr = binIndex (threshold);
            first = (binLower (kr) + 0.5 * kHistogramBinLu >= threshold) ? kr : kr + 1;
        }
        std::uint64_t n = 0;
        for (int k = first; k < kHistogramBins; ++k)
            n += h.counts[(std::size_t) k];
        if (n == 0)
        {
            range = kUndefined;
            return;
        }
        // Tech 3342: sorted values, 1-based index round((n - 1) p + 1) -> 0-based rank round((n - 1) p).
        const auto rankLow = (std::uint64_t) std::llround ((double) (n - 1) * 0.10);
        const auto rankHigh = (std::uint64_t) std::llround ((double) (n - 1) * 0.95);
        int low = -1, high = -1;
        std::uint64_t cumulative = 0;
        for (int k = first; k < kHistogramBins; ++k)
        {
            cumulative += h.counts[(std::size_t) k];
            if (low < 0 && cumulative > rankLow)
                low = k;
            if (cumulative > rankHigh)
            {
                high = k;
                break;
            }
        }
        range = (low >= 0 && high >= low) ? kHistogramBinLu * (double) (high - low) : kUndefined;
    }

    double fs = 48000.0;
    int channels = 2, subBlockLength = 4800;
    bool prepared = false;

    std::array<KWeightingFilter, kMaxChannels> kWeighting {};
    std::array<TruePeakChannel, kMaxChannels> truePeak {};

    double subBlockSum = 0.0;
    int subBlockCount = 0;
    std::array<double, kShortTermSubBlocks> subBlocks {};
    int subBlockWrite = 0, subBlocksFilled = 0;

    Histogram gatingHistogram, rangeHistogram;

    double momentary = kUndefined, shortTerm = kUndefined, integrated = kUndefined, range = kUndefined;
    double samplePeak = 0.0;
    bool haveSamples = false;
    std::uint64_t updates = 0;
};

} // namespace zygote::dsp

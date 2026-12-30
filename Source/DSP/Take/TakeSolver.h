#pragma once

#include "DSP/Take/TakeFrame.h"
#include "DSP/Take/TakePlan.h"

#include <iterator>
#include <limits>
#include <memory>
#include <span>

namespace zygote::dsp
{
struct AvdaParameters;

/** The settings a take depends on: those it was read with and those of now. */
struct TakeSettings
{
    double amount = 1.0, thresholdDb = -24.0, ratio = 3.0, kneeDb = 8.0, inputGainDb = 0.0, outputGainDb = 0.0, mix = 1.0;
    double distance = 0.0, distanceMaxGainDb = 12.0, distanceGuard = 0.75;
    double loudness = 0.0;
    double targetLufs = std::numeric_limits<double>::quiet_NaN(); // NaN: no target
    bool truePeak = false;
    double ceilingDb = -1.0;
    // LEARN CLOSE: the reference the user fixed (NaN: none).
    double pinnedLevelDb = std::numeric_limits<double>::quiet_NaN(), pinnedSemitones = std::numeric_limits<double>::quiet_NaN(),
           pinnedTiltDb = std::numeric_limits<double>::quiet_NaN();

    [[nodiscard]] static TakeSettings from (const AvdaParameters& p) noexcept;
    /** Equal, with "none" (NaN) equal to "none". */
    [[nodiscard]] bool operator== (const TakeSettings& o) const noexcept
    {
        const double a[] = { amount, thresholdDb, ratio, kneeDb, inputGainDb, outputGainDb, mix, distance, distanceMaxGainDb,
                             distanceGuard, loudness, targetLufs, ceilingDb, pinnedLevelDb, pinnedSemitones, pinnedTiltDb };
        const double b[] = { o.amount, o.thresholdDb, o.ratio, o.kneeDb, o.inputGainDb, o.outputGainDb, o.mix, o.distance, o.distanceMaxGainDb,
                             o.distanceGuard, o.loudness, o.targetLufs, o.ceilingDb, o.pinnedLevelDb, o.pinnedSemitones, o.pinnedTiltDb };
        for (std::size_t i = 0; i < std::size (a); ++i)
            if (! (a[i] == b[i] || (a[i] != a[i] && b[i] != b[i])))
                return false;
        return truePeak == o.truePeak;
    }
};

/** Turns a take that was read into its gains, docs/DSP_MATHEMATICS.md section 19. Knows the whole take, so every
    gain is right from the first syllable and changes where a change is not heard.

    distance   the live engine's model (section 12: level at the pitch sung, darker tone = less effort, dead zone,
               margins over the background) with averages over whole passages instead of the last second. The passages
               come from the friction law on the level of the vowels.
    delivery   smart loudness: the exact minimum of loudness error plus audible movement (section 18.2), then one
               constant that brings the whole take to the target through a model of the limiter. Without smart loudness
               the constant alone.
    What was measured in front of the delivery gain is corrected for the settings changed since the reading through
    the static curve of the leveler, so a knob can be moved without reading again. Off the audio thread; allocates. */
class TakeSolver
{
public:
    /** frames[i] is tick firstTick + i. readWith: settings per frame through `settingsIndex` (one entry per reading). */
    [[nodiscard]] static std::unique_ptr<TakePlan> solve (std::span<const TakeFrame> frames, std::int64_t firstTick, int samplesPerTick,
                                                          std::span<const TakeSettings> readings, std::span<const std::uint8_t> settingsIndex,
                                                          const TakeSettings& now);

    /** BS.1770 integrated loudness from K-weighted powers of 10 ms (channel sums); ticks with power < 0 are left out. */
    [[nodiscard]] static double integratedLufs (std::span<const double> powers);

    // Price of a change of distance, seconds of a 100 % error of power per dB (times LoudnessModel::audibility), and
    // how much voice a passage needs before its tone is believed. Chosen on 180 cases of the M12 material (level
    // drops, distances, changes of effort), checked on the other 180.
    static constexpr double kPriceDistance = 5.0;
    static constexpr double kToneSeconds = 3.0;
};

} // namespace zygote::dsp

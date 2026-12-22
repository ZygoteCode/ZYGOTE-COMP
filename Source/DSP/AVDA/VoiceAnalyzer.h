#pragma once

#include "DSP/AVDA/AvdaParameters.h"
#include "DSP/Core/MathUtils.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <string>

namespace zygote::dsp
{
/** Statistics gathered while the voice is active (docs/DSP_MATHEMATICS.md section 9).
    Plain data: copied as a whole between threads. */
struct VoiceStats
{
    static constexpr int kBins = 200;           // 0.5 dB bins from -100 to 0 dB
    static constexpr double kBinDb = 0.5, kMinDb = -100.0;

    std::array<std::uint32_t, kBins> levelHistogram {};   // leveler detector level, active ticks
    std::array<std::uint32_t, kBins> phraseHistogram {};  // gated phrase level, active ticks
    std::uint32_t activeTicks = 0;
    std::uint32_t sibilantTicks = 0;      // sibilance confidence > 0.5
    std::uint32_t plosiveOnsets = 0;      // rising edges of plosive confidence through 0.5
    std::uint32_t articulationOnsets = 0;
    double sibilanceExcessSum = 0.0;      // sum of (sibilance level - phrase body level) over sibilant ticks
    double vlfPowerSum = 0.0, bodyPowerSum = 0.0, hiPowerSum = 0.0;
    double floorDbLast = -120.0;
    double tickSeconds = 0.0;             // duration of one analysis tick
    // v0.4: syllable spread (1.25 x MAD of the syllable peaks, at each finished syllable) and the
    // share of active voice that the distance engine reads as distance (deficit > 4 dB, effort < 0.3).
    static constexpr int kSpreadBins = 80;                 // 0.25 dB bins from 0 to 20 dB
    static constexpr double kSpreadBinDb = 0.25;
    std::array<std::uint32_t, kSpreadBins> syllableSpreadHistogram {};
    std::uint32_t syllables = 0;
    std::uint32_t distanceLikeTicks = 0;

    [[nodiscard]] double activeSeconds() const noexcept { return activeTicks * tickSeconds; }
    [[nodiscard]] double levelPercentile (double p) const noexcept { return percentile (levelHistogram, p); }
    [[nodiscard]] double phrasePercentile (double p) const noexcept { return percentile (phraseHistogram, p); }

    static double percentile (const std::array<std::uint32_t, kBins>& h, double p) noexcept;
    static int binOf (double db) noexcept
    {
        return std::clamp ((int) ((db - kMinDb) / kBinDb), 0, kBins - 1);
    }
};

/** Real-time side: accumulates VoiceStats at control rate and publishes a copy every ~250 ms
    through a lock-free triple buffer (each buffer is owned by one thread at a time, so there is
    no data race). update() runs on the audio thread only and never allocates or blocks;
    readSnapshot() must be called from a single other thread (the message thread). */
class VoiceAnalyzer
{
public:
    void prepare (double sampleRate, int controlInterval) noexcept;
    void reset() noexcept;

    struct Tick
    {
        bool active;
        double levelerDb, phraseDb, phraseBodyDb, floorDb;
        double confSibilance, confPlosive, sibilanceDb;
        bool articulationOnset;
        double vlfPower, bodyPower, hiPower;
        bool syllableFinished = false;       // v0.4
        double syllableSpreadDb = 0.0;
        double distanceDeficitDb = 0.0, distanceEffort = 0.0;
    };

    void update (const Tick& t) noexcept;

    /** Copies the latest published statistics (single reader thread). */
    void readSnapshot (VoiceStats& out) noexcept;

private:
    void publish() noexcept;

    static constexpr int kFresh = 4, kIndexMask = 3;
    VoiceStats working;
    std::array<VoiceStats, 3> buffers {};
    int backIndex = 0, frontIndex = 2;          // writer-owned / reader-owned
    std::atomic<int> middle { 1 };              // shared slot index | kFresh
    int ticksPerPublish = 1, ticksSincePublish = 0;
    bool plosiveArmed = true;
};

/** Message-thread side: turns statistics into recommended settings. Pure and deterministic. */
struct Recommendation
{
    AvdaParameters parameters;   // full parameter set (mode defaults with recommended values)
    double confidence = 0.0;     // 0..1, grows with the amount of active voice analysed
    double medianLevelDb = 0.0, dynamicRangeDb = 0.0, phraseRangeDb = 0.0, snrDb = 0.0;
    double sibilantShare = 0.0, plosivesPerMinute = 0.0, onsetsPerSecond = 0.0, lowFrequencyRatioDb = 0.0;
    double syllableSpreadDb = 0.0, distanceShare = 0.0;   // v0.4
    std::string summary;
};

Recommendation recommendSettings (const VoiceStats& stats, AvdaMode mode) noexcept;

} // namespace zygote::dsp

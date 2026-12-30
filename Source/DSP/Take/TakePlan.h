#pragma once

#include "DSP/Core/MathUtils.h"

#include <cmath>
#include <cstdint>
#include <vector>

namespace zygote::dsp
{
/** What the engine starts from when playback starts at a place of the timeline it has read. */
struct TakeSeed
{
    float floorDb = -110.0f, phraseDb = -120.0f, phraseBodyDb = -120.0f, voiceDb = -120.0f;
    float syllableDb = 0.0f, syllableSpreadDb = 3.0f;
    bool syllableKnown = false, voiceKnown = false, valid = false;
};

/** The gains of a take that was read, on the host's timeline (TakeSolver writes it, the audio thread only reads it).
    Tick i covers the host samples [i H, (i + 1) H), H = samples per 10 ms. A gain changes from the value of tick i - 1
    to the value of tick i in a straight line during tick i. */
struct TakePlan
{
    static constexpr int kSeedEvery = 50; // ticks

    std::int64_t firstTick = 0;
    int samplesPerTick = 480;
    std::vector<float> distanceDb, deliveryDb, inputDb;
    std::vector<std::uint8_t> known;      // ticks that were read
    std::vector<TakeSeed> seeds;          // one every kSeedEvery ticks
    bool hasDistance = false, hasDelivery = false;
    double usualLoudnessDb = -120.0, restDb = 0.0; // for the live stage, should it have to take over

    [[nodiscard]] static std::int64_t floorDiv (std::int64_t a, std::int64_t b) noexcept
    {
        return a >= 0 ? a / b : -((-a + b - 1) / b);
    }
    [[nodiscard]] std::int64_t tickOf (std::int64_t hostSample) const noexcept { return floorDiv (hostSample, samplesPerTick); }
    [[nodiscard]] bool isKnown (std::int64_t tick) const noexcept
    {
        const auto i = tick - firstTick;
        return i >= 0 && i < (std::int64_t) known.size() && known[(std::size_t) i] != 0;
    }
    [[nodiscard]] double at (const std::vector<float>& gains, std::int64_t hostSample) const noexcept
    {
        const auto tick = tickOf (hostSample);
        const auto i = tick - firstTick;
        if (i < 0 || i >= (std::int64_t) gains.size())
            return 0.0;
        const double now = gains[(std::size_t) i];
        const double before = i > 0 ? (double) gains[(std::size_t) i - 1] : now;
        if (now == before)
            return now;
        return before + (now - before) * (double) (hostSample - tick * samplesPerTick + 1) / samplesPerTick;
    }
    [[nodiscard]] double inputLevelDb (std::int64_t tick) const noexcept
    {
        const auto i = tick - firstTick;
        return i >= 0 && i < (std::int64_t) inputDb.size() ? (double) inputDb[(std::size_t) i] : kFloorDb;
    }
    [[nodiscard]] TakeSeed seedAt (std::int64_t tick) const noexcept
    {
        const auto i = (tick - firstTick) / kSeedEvery;
        return tick >= firstTick && i < (std::int64_t) seeds.size() ? seeds[(std::size_t) i] : TakeSeed {};
    }
};

/** Is the audio that plays now the audio that was read? Compares the level of every tick with the one of the plan; a
    constant difference is allowed (the clip was turned up or down). Eight ticks in a row are not needed to say no:
    a level that wanders more than 4 dB from the usual difference counts against, four such ticks end the trust, and
    it returns when they have been made good. */
class TakeTrust
{
public:
    void restart() noexcept { bad = 0; started = false; trusted = true; offset = 0.0; }

    bool update (double playedDb, double readDb) noexcept
    {
        if (std::max (playedDb, readDb) < -75.0)
            return trusted; // silence proves nothing
        const double d = std::max (playedDb, -90.0) - std::max (readDb, -90.0);
        if (! started)
        {
            started = true;
            offset = std::abs (d) < 24.0 ? d : 0.0;
        }
        if (std::abs (d - offset) > 4.0)
            bad = std::min (bad + 1, 12);
        else
        {
            offset += 0.1 * (d - offset);
            bad = std::max (bad - 1, 0);
        }
        if (bad >= 4)
            trusted = false;
        else if (bad == 0)
            trusted = true;
        return trusted;
    }
    [[nodiscard]] bool isTrusted() const noexcept { return trusted; }

private:
    int bad = 0;
    bool started = false, trusted = true;
    double offset = 0.0;
};

} // namespace zygote::dsp

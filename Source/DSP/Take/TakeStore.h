#pragma once

#include "DSP/Take/TakeFrame.h"
#include "DSP/Take/TakeSolver.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace zygote::dsp
{
/** A take on the host's timeline: the rows the audio thread measured, put at their place. A later reading replaces what
    it plays over and leaves the rest. Message thread (or a worker with a copy); allocates. */
class TakeStore
{
public:
    static constexpr std::int64_t kMaxTicks = 3 * 3600 * 100; // three hours from the first to the last tick

    void clear()
    {
        frames.clear();
        settingsIndex.clear();
        readings.clear();
        first = 0;
        ++version;
    }

    /** A reading starts with these settings. */
    void beginReading (const TakeSettings& s, int samplesPerTickNow, double sampleRate)
    {
        if (samplesPerTickNow != samplesPerTick && ! frames.empty())
            clear(); // another sample rate: the old ticks are not where they were
        samplesPerTick = samplesPerTickNow;
        rate = sampleRate;
        if (readings.empty() || ! (readings.back() == s))
        {
            if (readings.size() >= 255)
                readings.erase (readings.begin() + 1, readings.end()); // never in practice: keeps the index small
            readings.push_back (s);
        }
    }

    void add (const TakeRow& r)
    {
        if (TakeFrame* f = at (r.inputTick))
        {
            f->in = r.in;
            f->hasInput = true;
        }
        if (TakeFrame* f = at (r.loudnessTick))
            f->out.loudnessDb = r.out.loudnessDb;
        if (TakeFrame* f = at (r.powerTick))
        {
            f->out.powerDb = r.out.powerDb;
            f->out.peakDb = r.out.peakDb;
            f->hasOutput = true;
            settingsIndex[(std::size_t) (r.powerTick - first)] = (std::uint8_t) (readings.empty() ? 0 : readings.size() - 1);
        }
        ++version;
    }

    [[nodiscard]] std::unique_ptr<TakePlan> solve (const TakeSettings& now) const
    {
        return TakeSolver::solve (frames, first, samplesPerTick, readings, settingsIndex, now);
    }

    [[nodiscard]] bool isEmpty() const noexcept { return frames.empty(); }
    [[nodiscard]] std::int64_t firstTick() const noexcept { return first; }
    [[nodiscard]] const std::vector<TakeFrame>& all() const noexcept { return frames; }
    [[nodiscard]] const std::vector<TakeSettings>& allReadings() const noexcept { return readings; }
    [[nodiscard]] const std::vector<std::uint8_t>& allSettingsIndex() const noexcept { return settingsIndex; }
    /** Replaces everything (a saved take). */
    void assign (std::vector<TakeFrame> f, std::vector<std::uint8_t> index, std::vector<TakeSettings> r, std::int64_t firstTickNow,
                 int samplesPerTickNow, double sampleRate)
    {
        frames = std::move (f);
        settingsIndex = std::move (index);
        settingsIndex.resize (frames.size(), (std::uint8_t) 0);
        readings = std::move (r);
        first = firstTickNow;
        samplesPerTick = samplesPerTickNow;
        rate = sampleRate;
        ++version;
    }
    [[nodiscard]] int tickSamples() const noexcept { return samplesPerTick; }
    [[nodiscard]] double sampleRate() const noexcept { return rate; }
    /** Counts up whenever something changes. */
    [[nodiscard]] std::uint64_t changes() const noexcept { return version; }
    [[nodiscard]] double secondsRead() const noexcept
    {
        return 0.01 * (double) std::count_if (frames.begin(), frames.end(), [] (const TakeFrame& f) { return f.hasInput; });
    }

private:
    TakeFrame* at (std::int64_t tick)
    {
        if (frames.empty())
            first = tick;
        if (tick < first)
        {
            const auto missing = first - tick;
            if (missing + (std::int64_t) frames.size() > kMaxTicks)
                return nullptr;
            frames.insert (frames.begin(), (std::size_t) missing, TakeFrame {});
            settingsIndex.insert (settingsIndex.begin(), (std::size_t) missing, (std::uint8_t) 0);
            first = tick;
        }
        const auto i = (std::size_t) (tick - first);
        if (i >= frames.size())
        {
            if ((std::int64_t) i >= kMaxTicks)
                return nullptr;
            frames.resize (i + 1);
            settingsIndex.resize (i + 1, (std::uint8_t) 0);
        }
        return &frames[i];
    }

    std::vector<TakeFrame> frames;
    std::vector<std::uint8_t> settingsIndex;
    std::vector<TakeSettings> readings;
    std::int64_t first = 0;
    int samplesPerTick = 480;
    double rate = 48000.0;
    std::uint64_t version = 0;
};

} // namespace zygote::dsp

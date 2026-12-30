#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace zygote::dsp
{
/** READ TAKE (v0.5), docs/DSP_MATHEMATICS.md section 19: what the engine measures in 10 ms of a take, on the host's
    timeline. Plain data. */
struct TakeInputFrame
{
    float inputDb = -120.0f;     // K-weighted level of the input: tells later whether the same audio is playing
    float levelDb = -120.0f;     // the distance engine's level: K-weighted, averaged in dB over its vowel samples
    float tiltDb = 0.0f;         // 3-8 kHz against that level, noise removed, same samples
    float semitones = std::numeric_limits<float>::quiet_NaN(); // pitch re 100 Hz while there is one
    float noiseDb = -110.0f;     // background
    float distanceDb = 0.0f;     // gain the live distance engine gave
    float detectorDb = -120.0f;  // leveler detector, with the gains before it
    float share = 0.0f;          // 0..1, part of the tick that entered the vowel measures
    std::int8_t vowel = -1;      // vowel cell
    bool usable = false;         // active voice, no breath, no pop
    // What the engine had learnt by then, to start from when playback starts here.
    float floorDb = -110.0f, phraseDb = -120.0f, phraseBodyDb = -120.0f, voiceDb = -120.0f;
    float syllableDb = 0.0f, syllableSpreadDb = 3.0f;
    bool syllableKnown = false, voiceKnown = false;
};

/** The signal in front of the delivery gain in the same 10 ms. */
struct TakeOutputFrame
{
    float loudnessDb = -120.0f;  // EarLoudness
    float powerDb = -120.0f;     // K-weighted power, channel sum (BS.1770 without its offset)
    float peakDb = -120.0f;      // sample peak
};

struct TakeFrame
{
    TakeInputFrame in;
    TakeOutputFrame out;
    bool hasInput = false, hasOutput = false;
};

/** One tick on its way from the audio thread to the message thread. With lookahead the output belongs to an earlier
    place of the timeline than the input measured at the same time. */
struct TakeRow
{
    std::int64_t inputTick = 0, loudnessTick = 0, powerTick = 0;
    TakeInputFrame in;
    TakeOutputFrame out;
};

/** Lock-free queue for one writer (audio thread) and one reader (message thread). Allocated once. */
class TakeQueue
{
public:
    explicit TakeQueue (std::size_t capacity = 16384) : rows (capacity) {}

    bool push (const TakeRow& r) noexcept
    {
        const auto w = write.load (std::memory_order_relaxed);
        const auto next = (w + 1) % rows.size();
        if (next == read.load (std::memory_order_acquire))
        {
            lost.store (true, std::memory_order_relaxed);
            return false;
        }
        rows[w] = r;
        write.store (next, std::memory_order_release);
        return true;
    }

    bool pop (TakeRow& r) noexcept
    {
        const auto q = read.load (std::memory_order_relaxed);
        if (q == write.load (std::memory_order_acquire))
            return false;
        r = rows[q];
        read.store ((q + 1) % rows.size(), std::memory_order_release);
        return true;
    }

    /** True once if the reader was too slow for the writer. */
    bool takeOverflow() noexcept { return lost.exchange (false, std::memory_order_relaxed); }

private:
    std::vector<TakeRow> rows;
    std::atomic<std::size_t> write { 0 }, read { 0 };
    std::atomic<bool> lost { false };
};

} // namespace zygote::dsp

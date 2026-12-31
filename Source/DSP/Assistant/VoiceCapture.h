#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>

namespace zygote::dsp
{
/** The audio thread's part of the assistant: keeps the input while somebody speaks or sings, in memory made
    beforehand, and stops when it is full. Pauses longer than 0.7 s are left out, so that 15 s of recording are 15 s
    of a voice with its short pauses.

    Append only: what lies before written() is complete and never changes again, so another thread may read it at any
    time. The audio thread calls offer() before the engine runs (which works in place) and keep() after it, when it is
    known whether there was a voice. */
class VoiceCapture
{
public:
    static constexpr double kLongestPauseSeconds = 0.7;

    /** Allocates: not on the audio thread. */
    VoiceCapture (double rate, int numChannels, double seconds)
        : fs (rate), channels (std::clamp (numChannels, 1, 2)), capacity ((int) (seconds * rate)), longestPause ((int) (kLongestPauseSeconds * rate)),
          pause (longestPause + 1) // nothing before the first voice
    {
        for (int c = 0; c < channels; ++c)
            audio[(std::size_t) c].assign ((std::size_t) capacity, 0.0f);
    }

    // Audio thread ---------------------------------------------------------------------------------------------
    void offer (const float* const* in, int numChannels, int numSamples) noexcept
    {
        const int at = filled.load (std::memory_order_relaxed);
        offered = std::min (numSamples, capacity - at);
        for (int c = 0; c < channels; ++c)
            std::copy_n (in[std::min (c, numChannels - 1)], offered, audio[(std::size_t) c].data() + at);
    }
    void keep (bool voice, int numSamples) noexcept
    {
        heardSamples.fetch_add (numSamples, std::memory_order_relaxed);
        pause = voice ? 0 : std::min (pause + numSamples, longestPause + 1);
        if (pause <= longestPause)
        {
            if (voice)
                voiceSamples.fetch_add (offered, std::memory_order_relaxed);
            filled.store (filled.load (std::memory_order_relaxed) + offered, std::memory_order_release);
        }
        silence.store (voice ? 0 : silence.load (std::memory_order_relaxed) + numSamples, std::memory_order_relaxed);
        offered = 0;
    }

    // Any thread -----------------------------------------------------------------------------------------------
    [[nodiscard]] int written() const noexcept { return filled.load (std::memory_order_acquire); }
    [[nodiscard]] bool isFull() const noexcept { return written() >= capacity; }
    [[nodiscard]] double secondsKept() const noexcept { return written() / fs; }
    [[nodiscard]] double secondsOfVoice() const noexcept { return voiceSamples.load (std::memory_order_relaxed) / fs; }
    /** Since the start, pauses included; and since the last voice. */
    [[nodiscard]] double secondsHeard() const noexcept { return (double) heardSamples.load (std::memory_order_relaxed) / fs; }
    [[nodiscard]] double secondsOfSilence() const noexcept { return (double) silence.load (std::memory_order_relaxed) / fs; }
    [[nodiscard]] double sampleRate() const noexcept { return fs; }
    [[nodiscard]] int numChannels() const noexcept { return channels; }
    [[nodiscard]] const float* channel (int c) const noexcept { return audio[(std::size_t) c].data(); }

private:
    const double fs;
    const int channels, capacity, longestPause;
    std::array<std::vector<float>, 2> audio;
    int pause, offered = 0; // audio thread only
    std::atomic<int> filled { 0 };
    std::atomic<std::int64_t> voiceSamples { 0 }, heardSamples { 0 }, silence { 0 };
};

} // namespace zygote::dsp

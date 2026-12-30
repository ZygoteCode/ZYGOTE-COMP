#pragma once

#include "DSP/AVDA/AvdaParameters.h"
#include "DSP/AVDA/VoiceAnalyzer.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace zygote::dsp
{
/** The assistant (v0.5), docs/DSP_MATHEMATICS.md section 20: listens to 15 s of a voice, tries dozens of settings on the
    real engine and proposes up to three. It does not guess: every candidate is a full run over what was heard, and it is
    judged by what it did.

    What is measured on every run (the first 3 s are left to the engine to settle):
      spread   how uneven the voice sounds: standard deviation of its loudness (EarLoudness, 400 ms in sones), dB
      pumping  how much the gain is heard moving by itself: just noticeable steps per second of voice, from the changes
               of gain over 30 ms that the voice does not explain. A gain that falls while the voice rises, by less than
               the voice rises, only makes the contrast smaller; what goes beyond that, or moves under a steady sound,
               counts, with the audibility of the friction law (section 18.4)
      lift     how much closer background and breaths came to the voice, dB
      crest    peaks (95th percentile of 50 ms maxima) over loudness, dB

    Three aims, one judge: spread squared plus a price for everything that is heard as processing.
      Natural  high prices: the light hand
      Even     the most even voice that does not pump
      Forward  the same, and the lower the crest the better: dense, close
    A proposal has to beat the untouched voice under its own judge in both halves of the recording, otherwise it is not
    made; one that says the same as another is left out. What the voice needs beside its dynamics (de-ess, pops, breaths, distance)
    follows from the diagnosis, the same for all three, and every proposal leaves the loudness where it was.

    40 settings spread evenly over musical ranges (a Halton sequence), then 6 around each pick. The same recording and
    the same starting point give the same answer. Off the audio thread; allocates; JUCE-independent. */
class Assistant
{
public:
    static constexpr double kListenSeconds = 15.0, kSettleSeconds = 3.0;
    static constexpr int kWide = 40, kLocal = 6;

    struct Measures
    {
        double spreadDb = 0.0, pumping = 0.0, liftDb = 0.0, crestDb = 0.0, loudnessLufs = -120.0, meanReductionDb = 0.0;
        std::array<double, 2> halfSpreadDb {}, halfPumping {};
        bool valid = false;
    };
    enum Kind
    {
        Natural = 0,
        Even,
        Forward
    };
    static constexpr int kNumKinds = 3;
    struct Proposal
    {
        AvdaParameters parameters;
        Measures measures;
        bool valid = false;
    };
    struct Diagnosis
    {
        double voiceSeconds = 0.0;
        double phraseRangeDb = 0.0;     // loudness of the phrases, 90th - 10th percentile
        double spreadDb = 0.0;          // of the untouched voice, like Measures
        double backgroundDb = -120.0;   // against the voice
        double breathsPerMinute = 0.0, breathDb = -120.0; // against the voice
        double popsPerMinute = 0.0, sibilanceDb = -120.0; // sibilants against the vowels
        double distanceShare = 0.0, distanceDb = 0.0;     // share of the voice that sounds far, largest drop
        double roomT60 = 0.0;
        double peakDb = -120.0;
        bool clipped = false, enoughVoice = false;
        std::vector<std::string> lines; // plain sentences for the interface
    };

    /** audio: 1 or 2 channels, copied (and brought to 44.1 / 48 kHz). base: the user's settings; what is not searched stays as
        it is there. */
    void prepare (const float* const* audio, int numChannels, int numSamples, double sampleRate, const AvdaParameters& base);
    /** Works out everything with `threads` threads (blocks). False when cancelled. */
    bool run (int threads, const std::atomic<bool>& cancel);

    [[nodiscard]] double progress() const noexcept;
    [[nodiscard]] const std::array<Proposal, kNumKinds>& proposals() const noexcept { return picks; }
    [[nodiscard]] const Diagnosis& diagnosis() const noexcept { return found; }
    /** The same measures for the settings the user had, and for the voice untouched. */
    [[nodiscard]] const Measures& current() const noexcept { return mine; }
    [[nodiscard]] const Measures& untouched() const noexcept { return dry; }

    [[nodiscard]] static const char* kindName (int kind) noexcept;

    /** The first step of run() alone: one pass over the recording to know the voice. After it measure() can judge any
        settings on that recording (tests and tools). */
    void listen();
    [[nodiscard]] Measures measure (const AvdaParameters& p) const;
    /** What the rules of AUTO would set on what was heard, for comparison. */
    [[nodiscard]] const AvdaParameters& autoSettings() const noexcept { return byRules; }

private:
    static constexpr int kDims = 8;
    using Point = std::array<double, kDims>;
    struct Tried
    {
        Point at {};
        Measures m;
    };

    [[nodiscard]] AvdaParameters settingsAt (const Point& u) const;
    [[nodiscard]] AvdaParameters finished (const Point& u, const Measures& m, int kind) const;
    /** What a setting costs under the judge of a kind: over the whole recording (half < 0) or one half of it. */
    [[nodiscard]] static double cost (const Measures& m, int kind, int half) noexcept;
    [[nodiscard]] static int choose (const std::vector<Tried>& all, int kind);

    double fs = 48000.0;
    int channels = 1;
    std::vector<std::vector<float>> clean;
    AvdaParameters base;
    AvdaParameters needs;      // base plus what the diagnosis asks for
    AvdaParameters byRules;
    double loudLevelDb = -20.0; // 90th percentile of the leveler's detector: the threshold is set from it
    // What the input is at every tick, the same for every candidate.
    std::vector<double> inputLoudness, audibility;
    std::vector<std::uint8_t> voice, quiet;
    double inputLufs = -120.0;
    std::array<Proposal, kNumKinds> picks {};
    Measures mine, dry;
    Diagnosis found;
    std::atomic<int> done { 0 };
};

} // namespace zygote::dsp

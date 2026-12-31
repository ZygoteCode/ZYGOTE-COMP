#pragma once

#include "DSP/AVDA/AvdaParameters.h"
#include "DSP/AVDA/VoiceAnalyzer.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace zygote::dsp
{
/** The assistant (v0.5), docs/DSP_MATHEMATICS.md section 20: listens to 15 s of a voice, tries some twenty settings on
    the real engine and proposes up to three. It does not guess: every candidate is a full run over what was heard, and it
    is judged by what it did.

    What is measured on every run (the recording is heard in a circle: its last 4 s first, for the engine to settle):
      spread   how uneven the voice sounds: standard deviation of its loudness (EarLoudness, 400 ms in sones), dB
      pumping  how much the gain is heard moving by itself: just noticeable steps per second of voice, from the changes
               of gain over 30 ms that the voice does not explain. A gain that falls after the voice has risen (or rises
               after it has fallen), by less than the voice changed, only makes the contrast smaller; what goes beyond
               that, or moves under a steady sound, counts, with the audibility of the friction law (section 18.4)
      lift     how much closer the background and the breaths came to the voice, dB
      crest    peaks (95th percentile of 50 ms maxima) over loudness, dB

    Three aims, one judge: spread squared plus a price for everything that is heard as processing.
      Natural  high prices: the light hand
      Even     the most even voice that does not pump
      Forward  low prices, and the lower the crest the better: dense, close
    Each aim has a recipe (ratio, syllable, memory, loudness...), found on trials over 12 voices. What a voice has its own
    opinion about is how much: the amount that suits it best is about the same in the first 15 s and in the rest of a take
    (r = 0.6, 27 voices); what suits it best in the syllable depth or in the ceiling of the peaks is not. So for every aim
    the amount is searched, and nothing else: six runs, a parabola through their costs, and its lowest point pulled
    towards the amount that suits most voices (by 75, 40 and 30 %), because 15 s are little.
    A proposal has to beat the untouched voice under its own judge, otherwise it is not made; one that says the same as
    another is left out. What the voice needs beside its dynamics (de-ess, pops, breaths, distance) follows from the
    diagnosis, the same for all three, and every proposal keeps the loudness the user has now.

    The same recording and the same starting point give the same answer. Off the audio thread; allocates; JUCE-independent. */
class Assistant
{
public:
    static constexpr double kListenSeconds = 15.0, kWarmSeconds = 4.0;

    struct Measures
    {
        double spreadDb = 0.0, pumping = 0.0, liftDb = 0.0, crestDb = 0.0, loudnessLufs = -120.0, meanReductionDb = 0.0;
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
        AvdaParameters parameters; // the user's settings with what the assistant sets
        Measures measures;         // of these very settings
        bool valid = false;
        std::string note;          // why there is none
    };
    struct Diagnosis
    {
        double voiceSeconds = 0.0;
        double phraseRangeDb = 0.0;     // loudness of the phrases, 90th - 10th percentile
        double spreadDb = 0.0;          // of the untouched voice, like Measures
        double backgroundDb = -120.0;   // against the voice
        double breathsPerMinute = 0.0, breathDb = -120.0; // against the voice
        double popsPerMinute = 0.0;
        double distanceShare = 0.0, distanceDb = 0.0;     // share of the voice that sounds far, largest drop
        double roomT60 = 0.0;
        bool clipped = false, enoughVoice = false;
        std::vector<std::string> lines; // plain sentences for the interface ("+-" stands for the sign)
    };

    /** Runs body (0) to body (count - 1), on as many threads as it likes, and returns when all are done. */
    using Parallel = std::function<void (int count, const std::function<void (int)>& body)>;

    /** audio: 1 or 2 channels, copied (and brought to 44.1 / 48 kHz). settings: the user's; what is not searched stays as
        it is there. */
    void prepare (const float* const* audio, int numChannels, int numSamples, double sampleRate, const AvdaParameters& settings);
    static constexpr int kAmounts = 6;
    /** Works everything out (blocks): `amounts` runs for every kind. False when cancelled. */
    bool run (const Parallel& parallel, const std::atomic<bool>& cancel, int amounts = kAmounts);
    /** Frees the copy of the recording; the answers stay. */
    void forgetAudio();

    /** 0..1, from any thread. */
    [[nodiscard]] double progress() const noexcept;
    [[nodiscard]] const std::array<Proposal, kNumKinds>& proposals() const noexcept { return picks; }
    [[nodiscard]] const Diagnosis& diagnosis() const noexcept { return found; }
    /** The same measures for the settings the user had, and for the voice untouched. */
    [[nodiscard]] const Measures& current() const noexcept { return mine; }
    [[nodiscard]] const Measures& untouched() const noexcept { return dry; }

    [[nodiscard]] static const char* kindName (int kind) noexcept;

    // For tests and tools -----------------------------------------------------------------------------------------
    /** The first step of run() alone: the recording is heard twice to know the voice. After it measure() can judge any
        settings on that recording. */
    void listen();
    [[nodiscard]] Measures measure (const AvdaParameters& p) const;
    /** The amount that suits most voices, for a kind (dB). */
    [[nodiscard]] static double usualAmount (int kind) noexcept;
    /** The recipe of a kind with this much reduction of the loud syllables (dB). */
    [[nodiscard]] AvdaParameters settingsFor (int kind, double reductionDb) const;
    /** What a setting costs under the judge of a kind (dB^2). */
    [[nodiscard]] double cost (const Measures& m, int kind) const noexcept;
    /** What the rules of AUTO would set on what was heard, for comparison. */
    [[nodiscard]] const AvdaParameters& autoSettings() const noexcept { return byRules; }

private:
    /** The settings as a user would set them: rounded, with the breath control a kind asks for. */
    [[nodiscard]] AvdaParameters finished (AvdaParameters p, const Measures& m, int kind) const;
    /** The user's settings with those of a trial, at the loudness the user has now. */
    [[nodiscard]] AvdaParameters merged (const AvdaParameters& trial, const Measures& m) const;
    [[nodiscard]] bool isCancelled() const noexcept { return stop != nullptr && stop->load (std::memory_order_relaxed); }

    double fs = 48000.0;
    int channels = 1;
    std::vector<std::vector<float>> clean;
    AvdaParameters users;       // as they came
    AvdaParameters base;        // the same without what comes after the dynamics (target, limiter) or adds latency
    AvdaParameters needs;       // base plus what the diagnosis asks for
    AvdaParameters byRules;
    double loudLevelDb = -20.0; // 90th percentile of the leveler's detector: the threshold is set from it
    // What the input is at every tick, the same for every candidate.
    std::vector<double> inputLoudness, audibility;
    std::vector<std::uint8_t> voice, quiet;
    double inputLufs = -120.0;
    std::array<Proposal, kNumKinds> picks {};
    Measures mine, dry;
    Diagnosis found;
    std::atomic<int> done { 0 }, toDo { 1 };
    const std::atomic<bool>* stop = nullptr;
};

} // namespace zygote::dsp

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/Assistant/Assistant.h"
#include "DSP/Assistant/VoiceCapture.h"
#include "Utilities/BackgroundThread.h"

#include <atomic>
#include <memory>
#include <vector>

namespace zygote
{
class ZygoteCompProcessor;

/** The assistant, plug-in side (docs/USER_MANUAL.md section 11, DSP_MATHEMATICS section 20).

    LISTEN: the audio thread keeps 15 s of the voice that passes (nothing is played twice, nothing leaves the computer).
    Then a few background threads of low priority run some twenty settings of the real engine over it; the plug-in goes on
    working meanwhile. Nothing changes by itself: a proposal is applied when the user chooses it, as one undo step, and
    "Yours" brings back what was set when the trials began. */
class AssistantController
{
public:
    explicit AssistantController (ZygoteCompProcessor& processor);
    ~AssistantController();

    enum class Phase
    {
        Idle,
        Listening, // waits for a voice and keeps it
        Trying,    // runs settings on it
        Ready      // proposals to choose from
    };
    static constexpr double kEnoughSeconds = 6.0;     // of recording, to go on before the 15 s are full
    static constexpr double kGiveUpSeconds = 60.0;    // of listening without that much voice
    static constexpr double kEndedSeconds = 4.0;      // of silence after enough voice: the passage is over

    // Message thread -------------------------------------------------------------------------------------------
    void listen();
    /** While listening: goes on with what was heard, or gives up when it is too little. While trying: cancels. */
    void stop();
    /** Applies a proposal (0 to 2), or the settings from before (kYours). One undo step. */
    void apply (int choice);
    static constexpr int kYours = -1, kNone = -2;
    /** Called at 10 Hz by the processor; tests and tools call it themselves. */
    void poll();
    /** Waits for the trials (tests and tools). */
    void finish();

    [[nodiscard]] Phase getPhase() const noexcept { return phase; }
    /** 0..1 of the present phase. */
    [[nodiscard]] double getProgress() const;
    [[nodiscard]] double getSecondsKept() const { return capture != nullptr ? capture->secondsKept() : 0.0; }
    /** The answers; only while Ready. */
    [[nodiscard]] const dsp::Assistant& getResult() const noexcept { return *assistant; }
    /** Which of them is set at this moment: 0 to 2, kYours, or kNone (a control was moved since). */
    [[nodiscard]] int getChosen() const;
    /** Why nothing came of the last listening; empty otherwise. */
    [[nodiscard]] const juce::String& getMessage() const noexcept { return message; }
    /** Counts up whenever something to show changes, except the progress. */
    [[nodiscard]] int getChangeCount() const noexcept { return changes; }

    /** The parameters a proposal sets, by ID. Nothing else is touched. */
    [[nodiscard]] static std::vector<std::pair<const char*, float>> valuesOf (const dsp::AvdaParameters& p);

    // Audio thread ---------------------------------------------------------------------------------------------
    /** Before the engine runs: the input as it came. */
    void offer (const float* const* in, int numChannels, int numSamples) noexcept;
    /** After it: whether there was a voice in the block. */
    void keep (bool voice, int numSamples) noexcept;

private:
    void go (Phase next, const juce::String& why = {});
    void startTrying();
    void write (const std::vector<std::pair<const char*, float>>& values, const juce::String& name);

    ZygoteCompProcessor& processor;
    Phase phase = Phase::Idle;
    int changes = 0;
    juce::String message, yourName;
    std::vector<std::pair<const char*, float>> yours;

    // The present recording, and older ones the audio thread has not let go of yet (it says which one it holds before
    // it writes to it: a hazard pointer).
    std::vector<std::unique_ptr<dsp::VoiceCapture>> captures;
    dsp::VoiceCapture* capture = nullptr;
    std::atomic<dsp::VoiceCapture*> captureForAudio { nullptr }, captureInAudio { nullptr };

    std::unique_ptr<dsp::Assistant> assistant = std::make_unique<dsp::Assistant>();
    std::atomic<bool> cancel { false }, busy { false }, succeeded { false };
    std::unique_ptr<BackgroundThread> worker; // one for every run; last: it is waited for

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AssistantController)
};

} // namespace zygote

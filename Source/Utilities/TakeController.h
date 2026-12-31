#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Take/TakeStore.h"
#include "Utilities/BackgroundThread.h"

#include <atomic>
#include <memory>
#include <vector>

namespace zygote
{
class ZygoteCompProcessor;

/** READ TAKE, plug-in side (docs/USER_MANUAL.md section 10, DSP_MATHEMATICS section 19).

    The audio thread measures the take while it plays and sends one row every 10 ms through a lock-free queue. The
    message thread (poll(), 10 Hz) puts the rows on the timeline, notices that playback has stopped, has the gains
    worked out in the background and hands the finished plan to the audio thread by swapping a pointer. The audio
    thread says which plan it holds before it uses it (a hazard pointer); no plan is deleted while it does. When a setting the gains depend on changes,
    they are worked out again from what was read; nothing has to be played twice. */
class TakeController
{
public:
    explicit TakeController (ZygoteCompProcessor& processor);
    ~TakeController();

    enum class Phase
    {
        Empty,    // nothing read
        Armed,    // READ TAKE pressed: waits for playback
        Reading,  // rows arrive
        Solving,  // the gains are being worked out
        Ready     // gains in use wherever the take was read
    };

    // Message thread -------------------------------------------------------------------------------------------
    /** Reads the next playback. What is already read stays, except where it is played over. */
    void startReading();
    /** Ends a reading before playback stops, or takes READ TAKE back. */
    void stopReading();
    void clear();
    /** Rows, state changes, solving. Called at 10 Hz by the processor; tests and tools call it themselves. */
    void poll();
    /** Waits for a running solution and takes it over (tests and tools). */
    void finish();

    [[nodiscard]] Phase getPhase() const noexcept { return phase; }
    [[nodiscard]] double getSecondsRead() const { return store.secondsRead(); }
    /** Host seconds of the last row that arrived. */
    [[nodiscard]] double getPosition() const noexcept { return position; }
    [[nodiscard]] const dsp::TakeStore& getTake() const noexcept { return store; }
    /** The plan in use, for drawing (message thread; valid until the next poll()). Null without one. */
    [[nodiscard]] const dsp::TakePlan* getPlan() const noexcept { return planForAudio.load (std::memory_order_relaxed); }
    /** Counts up when the take or its plan change. */
    [[nodiscard]] int getChangeCount() const noexcept { return changes; }
    /** True when the host has never told where its timeline is while playing: nothing can be read there. */
    [[nodiscard]] bool isTimelineMissing() const noexcept { return timelineMissing.load (std::memory_order_relaxed); }
    [[nodiscard]] bool isPlaying() const noexcept { return playing.load (std::memory_order_relaxed); }
    /** Where the host's playhead was in the last block, in seconds of its timeline; negative when it does not say. */
    [[nodiscard]] double getPlayheadSeconds() const noexcept { return playheadSeconds.load (std::memory_order_relaxed); }

    // Saved session (any non-audio thread) -------------------------------------------------------------------------
    [[nodiscard]] juce::ValueTree save() const;
    void restore (const juce::ValueTree& tree);
    static const juce::Identifier kTakeType;

    // Audio thread ---------------------------------------------------------------------------------------------
    void beginBlock (dsp::AvdaProcessor& engine, juce::AudioPlayHead* playHead, bool useTake) noexcept;

private:
    [[nodiscard]] dsp::TakeSettings settingsNow() const;
    void solve (const dsp::TakeSettings& s);
    void publish (std::unique_ptr<dsp::TakePlan> plan);
    void refreshArchive (bool force);

    ZygoteCompProcessor& processor;
    dsp::TakeStore store;
    Phase phase = Phase::Empty;
    int changes = 0, quietPolls = 0, settledPolls = 0;
    double position = 0.0;
    std::uint64_t solvedChanges = 0;
    dsp::TakeSettings solvedWith, lastSeen;

    std::unique_ptr<dsp::TakeQueue> queue;                 // made at the first reading, kept
    std::atomic<dsp::TakeQueue*> queueForAudio { nullptr };
    std::atomic<bool> playing { false }, timelineMissing { false };
    std::atomic<double> playheadSeconds { -1.0 };

    // The current plan, and the older ones the audio thread has not let go of yet.
    std::vector<std::unique_ptr<dsp::TakePlan>> plans;
    std::atomic<const dsp::TakePlan*> planForAudio { nullptr }, planInAudio { nullptr };

    juce::CriticalSection answerLock;
    std::unique_ptr<dsp::TakePlan> answer;
    std::atomic<bool> solving { false };

    // The take as compressed bytes, kept up to date for the host's state requests, and a take loaded off the message thread.
    mutable juce::CriticalSection archiveLock;
    juce::MemoryBlock archive, pendingArchive;
    std::uint64_t archivedChanges = 0;
    bool restorePending = false;

    std::unique_ptr<BackgroundThread> worker; // one for every solution; last: it is waited for

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TakeController)
};

} // namespace zygote

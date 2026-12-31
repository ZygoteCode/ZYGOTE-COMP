#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/AVDA/AvdaProcessor.h"
#include "Parameters/ParameterLayout.h"
#include "Presets/PresetManager.h"
#include "Utilities/AssistantController.h"
#include "Utilities/AutoController.h"
#include "Utilities/EditHistory.h"
#include "Utilities/TakeController.h"

namespace zygote
{
/** Lock-free meter values published by the audio thread once per block and read by the GUI.

    "Accumulated" fields hold the maximum since the GUI last read them: the audio thread raises
    them with a compare-exchange loop and the GUI reads-and-clears them with exchange(), so no
    short event is lost however the host's block size relates to the GUI refresh rate.
    The other fields hold the latest value. */
struct MeterState
{
    // accumulated maxima
    std::atomic<float> inputPeak[2] {}, outputPeak[2] {};
    std::atomic<float> grLeveler {}, grPeak {}, grBroadband {}, grSibilance {}, grPlosive {}, lift {};
    std::atomic<float> confArticulation {}, confSibilance {}, confPlosive {};
    std::atomic<float> syllableBoost {}, syllableCut {};   // H: largest boost / cut (both >= 0)
    std::atomic<float> grBreath {}, grTruePeak {};         // v0.3: breath attenuation, true-peak limiting
    std::atomic<bool> activeSeen { false }, nucleusSeen { false };
    std::atomic<int> syllablesFinished { 0 };             // running count (the GUI diffs it)
    // latest values
    std::atomic<float> inputRmsDb { -120.0f }, outputRmsDb { -120.0f };
    std::atomic<float> totalGainDb {}, floorDb { -120.0f }, phraseLevelDb { -120.0f }, autoGainDb {};
    std::atomic<float> syllableGainDb {}, distanceGainDb {}, distanceEffort {}, distanceDeficitDb {};
    std::atomic<bool> distancePinned { false };
    // v0.3: output loudness (NaN while undefined), loudness-target gain, room reduction
    std::atomic<float> momentaryLufs { std::numeric_limits<float>::quiet_NaN() };
    std::atomic<float> shortTermLufs { std::numeric_limits<float>::quiet_NaN() };
    std::atomic<float> integratedLufs { std::numeric_limits<float>::quiet_NaN() };
    std::atomic<float> loudnessRangeLu { std::numeric_limits<float>::quiet_NaN() };
    std::atomic<float> truePeakMaxDbtp { std::numeric_limits<float>::quiet_NaN() };
    std::atomic<float> targetGainDb {}, roomSuppressionDb {}, roomT60 { 0.5f }, roomT60Confidence {};
    std::atomic<bool> truePeakActive { false }, roomActive { false }, roomAvailable { false };
    std::atomic<int> numChannels { 2 };
    std::atomic<int> latencySamples { 0 };
    // v0.4: loudness-matched bypass gain, external side-chain (connected = the host feeds the bus)
    std::atomic<float> matchGainDb {};
    std::atomic<bool> sidechainActive { false }, sidechainConnected { false };
    // v0.5: phrase gain and guard of smart loudness, whether it knows the voice, whether a read take is in use
    std::atomic<float> phraseGainDb {}, noiseGuardDb {};
    std::atomic<bool> smartKnowsVoice { false }, takeInUse { false };

    static void raise (std::atomic<float>& a, float v) noexcept
    {
        float current = a.load (std::memory_order_relaxed);
        while (v > current && ! a.compare_exchange_weak (current, v, std::memory_order_relaxed)) {}
    }
    static float take (std::atomic<float>& a) noexcept { return a.exchange (0.0f, std::memory_order_relaxed); }
};

/** ZYGOTE COMP audio processor (JUCE side).

    All signal processing lives in the JUCE-independent zygote_dsp library; this class only
    adapts host callbacks, parameters, state and meters to it. */
class ZygoteCompProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    ZygoteCompProcessor();
    ~ZygoteCompProcessor() override;

    //==============================================================================
    void prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock) override;
    void releaseResources() override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    //==============================================================================
    bool hasEditor() const override { return true; }
    const juce::String getName() const override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorParameter* getBypassParameter() const override;

    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return state; }
    const MeterState& getMeters() const noexcept { return meters; }

    /** Created on first use, on the message thread (it reads preset files). */
    presets::PresetManager& getPresetManager();

    /** AUTO mode controller (message thread). Updated at 2 Hz by the processor's timer, so it
        keeps working with the editor closed. */
    AutoController& getAutoController() noexcept { return autoController; }
    /** Message thread: copies the latest voice statistics published by the DSP. */
    void readVoiceStatistics (dsp::VoiceStats& out) { avda.getVoiceAnalyzer().readSnapshot (out); }
    /** Any thread: the audio thread clears the statistics at the start of its next block. */
    void requestVoiceStatisticsReset() noexcept { statsResetRequested.store (true, std::memory_order_release); }

    /** Distance compensation reference (any thread; carried out by the audio thread at the start
        of its next block). Learn pins the close reference to the voice as it sounds now. */
    void requestDistanceLearn() noexcept { distanceCommand.store (kDistanceLearn, std::memory_order_release); }
    void requestDistanceRelease() noexcept { distanceCommand.store (kDistanceRelease, std::memory_order_release); }
    /** Result of the last learn request: 1 learned, -1 not enough voice yet, 0 none pending. */
    int takeDistanceLearnResult() noexcept { return distanceLearnResult.exchange (0, std::memory_order_acq_rel); }

    /** Any thread: the audio thread clears the output loudness meter at the start of its next block. */
    void requestLoudnessReset() noexcept { loudnessResetRequested.store (true, std::memory_order_release); }

    /** Current plugin latency as reported to the host (samples). */
    int getReportedLatency() const noexcept { return getLatencySamples(); }

    /** Undo / redo and A/B compare of the user's edits (message thread). */
    EditHistory& getEditHistory() noexcept { return history; }

    /** READ TAKE (v0.5; message thread). */
    TakeController& getTakeController() noexcept { return take; }
    /** The assistant that listens to 15 s (v0.5; message thread). */
    AssistantController& getAssistantController() noexcept { return assistant; }
    /** The parameters as the engine gets them (any thread). */
    [[nodiscard]] dsp::AvdaParameters readParameters() const noexcept { return reader.read(); }
    /** The reference LEARN CLOSE fixed: level, tone, pitch in semitones re 100 Hz; left alone when there is none. */
    void getPinnedDistanceReference (double& levelDb, double& tiltDb, double& semitones) const noexcept;

protected:
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

private:
    juce::AudioProcessorEditor* createEditor() override;
    void publishMeters() noexcept;
    void handleDistanceCommand() noexcept;
    void timerCallback() override;

    static constexpr int kDistanceNone = 0, kDistanceLearn = 1, kDistanceRelease = 2, kDistanceRestore = 3;

    juce::AudioProcessorValueTreeState state;
    EditHistory history;
    params::ParameterReader reader;
    dsp::AvdaProcessor avda;
    MeterState meters;
    juce::AudioParameterBool* bypassParameter = nullptr;
    std::unique_ptr<presets::PresetManager> presetManager;
    AutoController autoController { *this };
    TakeController take { *this };
    AssistantController assistant { *this };
    std::atomic<float>* useTake = nullptr;
    std::atomic<bool> statsResetRequested { false };
    std::atomic<bool> loudnessResetRequested { false };
    int timerTicks = 0;
    // Smart loudness starts from the gain at rest it had with the same target; kept with the session.
    std::atomic<float> knownDeliveryGain { std::numeric_limits<float>::quiet_NaN() };
    std::atomic<int> knownDeliveryTarget { 0 };
    std::atomic<bool> knownDeliveryRestored { false };

    // Learned distance reference: commands to the audio thread, the values it publishes (for
    // saving) and the values to restore from a loaded session.
    std::atomic<int> distanceCommand { kDistanceNone };
    std::atomic<int> distanceLearnResult { 0 };
    std::atomic<bool> publishedPinned { false };
    std::atomic<double> publishedLevel { 0.0 }, publishedLevelSlow { 0.0 }, publishedTilt { 0.0 }, publishedDepth { 0.0 },
        publishedPitch { 0.0 };
    std::atomic<double> restoreLevel { 0.0 }, restoreLevelSlow { 0.0 }, restoreTilt { 0.0 }, restoreDepth { 0.0 },
        restorePitch { 0.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZygoteCompProcessor)
};

} // namespace zygote

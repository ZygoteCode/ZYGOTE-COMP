#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/AVDA/AvdaProcessor.h"
#include "Parameters/ParameterLayout.h"
#include "Presets/PresetManager.h"
#include "Utilities/AutoController.h"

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
    std::atomic<bool> activeSeen { false };
    // latest values
    std::atomic<float> inputRmsDb { -120.0f }, outputRmsDb { -120.0f };
    std::atomic<float> totalGainDb {}, floorDb { -120.0f }, phraseLevelDb { -120.0f }, autoGainDb {};
    std::atomic<int> numChannels { 2 };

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

protected:
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

private:
    juce::AudioProcessorEditor* createEditor() override;
    void publishMeters() noexcept;
    void timerCallback() override { autoController.update(); }

    juce::AudioProcessorValueTreeState state;
    params::ParameterReader reader;
    dsp::AvdaProcessor avda;
    MeterState meters;
    juce::AudioParameterBool* bypassParameter = nullptr;
    std::unique_ptr<presets::PresetManager> presetManager;
    AutoController autoController { *this };
    std::atomic<bool> statsResetRequested { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZygoteCompProcessor)
};

} // namespace zygote

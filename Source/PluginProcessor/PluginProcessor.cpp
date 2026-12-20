#include "PluginProcessor/PluginProcessor.h"

#include "PluginEditor/PluginEditor.h"

namespace zygote
{
ZygoteCompProcessor::ZygoteCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      state (*this, nullptr, "ZYGOTE_COMP_STATE", params::createParameterLayout()),
      reader (state)
{
    bypassParameter = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (params::id::bypass));
    jassert (bypassParameter != nullptr);
    avda.setParameters (reader.read());
    startTimerHz (2);
}

ZygoteCompProcessor::~ZygoteCompProcessor()
{
    stopTimer();
}

const juce::String ZygoteCompProcessor::getName() const
{
    return "ZYGOTE COMP";
}

bool ZygoteCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in  = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();

    if (in != out)
        return false;

    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void ZygoteCompProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    avda.setParameters (reader.read());
    avda.prepare (sampleRate, maximumExpectedSamplesPerBlock, juce::jmax (1, getTotalNumInputChannels()));
    setLatencySamples (avda.getLatencySamples());
}

void ZygoteCompProcessor::releaseResources() {}

void ZygoteCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getTotalNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int c = numIn; c < getTotalNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);

    if (statsResetRequested.exchange (false, std::memory_order_acq_rel))
        avda.resetVoiceStatistics(); // plain struct reset: no allocation, no lock

    avda.setParameters (reader.read());
    avda.process (buffer.getArrayOfWritePointers(), juce::jmin (numIn, dsp::AvdaProcessor::kMaxChannels), numSamples);
    publishMeters();
}

void ZygoteCompProcessor::processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&)
{
    // Not used by hosts while getBypassParameter() is provided; the input already sits in the
    // buffer and the processor has zero latency, so pass-through is exact.
}

void ZygoteCompProcessor::publishMeters() noexcept
{
    const auto& t = avda.getBlockTelemetry();
    constexpr auto relaxed = std::memory_order_relaxed;
    for (int c = 0; c < 2; ++c)
    {
        MeterState::raise (meters.inputPeak[c], t.inputPeak[c]);
        MeterState::raise (meters.outputPeak[c], t.outputPeak[c]);
    }
    MeterState::raise (meters.grLeveler, t.grLevelerMax);
    MeterState::raise (meters.grPeak, t.grPeakMax);
    MeterState::raise (meters.grBroadband, t.grBroadbandMax);
    MeterState::raise (meters.grSibilance, t.grSibilanceMax);
    MeterState::raise (meters.grPlosive, t.grPlosiveMax);
    MeterState::raise (meters.lift, t.liftMean);
    MeterState::raise (meters.confArticulation, t.confArticulationMax);
    MeterState::raise (meters.confSibilance, t.confSibilanceMax);
    MeterState::raise (meters.confPlosive, t.confPlosiveMax);
    if (t.active)
        meters.activeSeen.store (true, relaxed);
    meters.inputRmsDb.store (t.inputRmsDb, relaxed);
    meters.outputRmsDb.store (t.outputRmsDb, relaxed);
    meters.totalGainDb.store (t.totalGainDb, relaxed);
    meters.floorDb.store (t.floorDb, relaxed);
    meters.phraseLevelDb.store (t.phraseLevelDb, relaxed);
    meters.autoGainDb.store (t.autoGainDb, relaxed);
    meters.numChannels.store (juce::jmin (2, getTotalNumInputChannels()), relaxed);
}

juce::AudioProcessorParameter* ZygoteCompProcessor::getBypassParameter() const
{
    return bypassParameter;
}

presets::PresetManager& ZygoteCompProcessor::getPresetManager()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (presetManager == nullptr)
        presetManager = std::make_unique<presets::PresetManager> (state);
    return *presetManager;
}

void ZygoteCompProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", params::kStateVersion, nullptr);
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void ZygoteCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (state.state.getType()))
            state.replaceState (juce::ValueTree::fromXml (*xml)); // v1: no migration needed yet
}

juce::AudioProcessorEditor* ZygoteCompProcessor::createEditor()
{
    return new ZygoteCompEditor (*this);
}

} // namespace zygote

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new zygote::ZygoteCompProcessor();
}

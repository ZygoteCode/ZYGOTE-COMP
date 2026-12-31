#include "PluginProcessor/PluginProcessor.h"

#include "PluginEditor/PluginEditor.h"

namespace zygote
{
ZygoteCompProcessor::ZygoteCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      state (*this, nullptr, "ZYGOTE_COMP_STATE", params::createParameterLayout()),
      history (*this, [] (const juce::String& pid) { return params::isMonitoringParameter (pid); },
               [] (const juce::String& pid) { return params::isExcludedFromPresets (pid); }),
      reader (state)
{
    bypassParameter = dynamic_cast<juce::AudioParameterBool*> (state.getParameter (params::id::bypass));
    jassert (bypassParameter != nullptr);
    useTake = state.getRawParameterValue (params::id::useTake);
    // Undo, redo and A/B carry the preset name with the values.
    history.getContext = [this] { return getPresetManager().getCurrentName(); };
    history.setContext = [this] (const juce::String& name) { getPresetManager().setCurrentName (name); };
    avda.setParameters (reader.read());
    startTimerHz (10);
}

void ZygoteCompProcessor::timerCallback()
{
    // The latency follows the lookahead parameter; the audio thread publishes the value the DSP
    // runs with, and the host is told from the message thread.
    const int latency = meters.latencySamples.load (std::memory_order_relaxed);
    if (latency != getLatencySamples())
        setLatencySamples (latency);
    if (++timerTicks % 5 == 0) // AUTO adaptation at 2 Hz
        autoController.update();
    take.poll();
    assistant.poll();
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
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;

    // Optional external side-chain (v0.4): off, mono or stereo.
    if (layouts.inputBuses.size() > 1)
    {
        const auto& key = layouts.getChannelSet (true, 1);
        return key.isDisabled() || key == juce::AudioChannelSet::mono() || key == juce::AudioChannelSet::stereo();
    }
    return true;
}

void ZygoteCompProcessor::prepareToPlay (double sampleRate, int maximumExpectedSamplesPerBlock)
{
    avda.setParameters (reader.read());
    avda.setKnownDeliveryGain (knownDeliveryGain.load(), knownDeliveryTarget.load());
    avda.prepare (sampleRate, maximumExpectedSamplesPerBlock, juce::jmax (1, getTotalNumInputChannels()));
    meters.latencySamples.store (avda.getLatencySamples(), std::memory_order_relaxed);
    setLatencySamples (avda.getLatencySamples());
}

void ZygoteCompProcessor::releaseResources() {}

void ZygoteCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn = getMainBusNumInputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int c = numIn; c < getMainBusNumOutputChannels(); ++c)
        buffer.clear (c, 0, numSamples);

    // External side-chain: the second input bus, when the host enables it.
    const float* key[dsp::AvdaProcessor::kMaxChannels] {};
    int numKey = 0;
    if (getBusCount (true) > 1)
        if (auto* bus = getBus (true, 1); bus != nullptr && bus->isEnabled())
        {
            const int first = bus->getChannelIndexInProcessBlockBuffer (0);
            numKey = juce::jmin (bus->getNumberOfChannels(), dsp::AvdaProcessor::kMaxChannels, buffer.getNumChannels() - first);
            for (int c = 0; c < numKey; ++c)
                key[c] = buffer.getReadPointer (first + c);
        }
    meters.sidechainConnected.store (numKey > 0, std::memory_order_relaxed);

    if (statsResetRequested.exchange (false, std::memory_order_acq_rel))
        avda.resetVoiceStatistics(); // plain struct reset: no allocation, no lock
    if (loudnessResetRequested.exchange (false, std::memory_order_acq_rel))
        avda.resetLoudnessMeter();   // flag only: the meter clears itself inside process()
    handleDistanceCommand();
    if (knownDeliveryRestored.exchange (false, std::memory_order_acq_rel)) // a session loaded after prepareToPlay
        avda.setKnownDeliveryGain (knownDeliveryGain.load(), knownDeliveryTarget.load());

    avda.setParameters (reader.read());
    take.beginBlock (avda, getPlayHead(), useTake->load (std::memory_order_relaxed) >= 0.5f);
    const int channels = juce::jmin (numIn, dsp::AvdaProcessor::kMaxChannels);
    assistant.offer (buffer.getArrayOfReadPointers(), channels, numSamples);
    avda.process (buffer.getArrayOfWritePointers(), channels, numSamples, nullptr, numKey > 0 ? key : nullptr, numKey);
    assistant.keep (avda.getBlockTelemetry().active, numSamples);
    publishMeters();
}

void ZygoteCompProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    // Hosts use the bypass parameter (getBypassParameter()); if one calls this anyway, the DSP
    // still runs in bypass so that the reported latency (lookahead) stays valid: its bypass path
    // is the input delayed by exactly that latency.
    const int numIn = getMainBusNumInputChannels();
    for (int c = numIn; c < getMainBusNumOutputChannels(); ++c)
        buffer.clear (c, 0, buffer.getNumSamples());
    auto p = reader.read();
    p.bypass = true;
    avda.setParameters (p);
    take.beginBlock (avda, getPlayHead(), useTake->load (std::memory_order_relaxed) >= 0.5f);
    const int channels = juce::jmin (numIn, dsp::AvdaProcessor::kMaxChannels);
    assistant.offer (buffer.getArrayOfReadPointers(), channels, buffer.getNumSamples());
    avda.process (buffer.getArrayOfWritePointers(), channels, buffer.getNumSamples());
    assistant.keep (avda.getBlockTelemetry().active, buffer.getNumSamples());
    publishMeters();
}

void ZygoteCompProcessor::handleDistanceCommand() noexcept
{
    switch (distanceCommand.exchange (kDistanceNone, std::memory_order_acq_rel))
    {
        case kDistanceLearn:
            distanceLearnResult.store (avda.learnDistanceReference() ? 1 : -1, std::memory_order_release);
            break;
        case kDistanceRelease:
            avda.releaseDistanceReference();
            break;
        case kDistanceRestore:
            avda.restoreDistanceReference (restoreLevel.load (std::memory_order_relaxed),
                                           restoreLevelSlow.load (std::memory_order_relaxed),
                                           restoreTilt.load (std::memory_order_relaxed),
                                           restoreDepth.load (std::memory_order_relaxed),
                                           restorePitch.load (std::memory_order_relaxed));
            break;
        default:
            break;
    }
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
    MeterState::raise (meters.grBreath, t.grBreathMax);
    MeterState::raise (meters.grTruePeak, t.truePeakGrMax);
    meters.momentaryLufs.store (t.momentaryLufs, relaxed);
    meters.shortTermLufs.store (t.shortTermLufs, relaxed);
    meters.integratedLufs.store (t.integratedLufs, relaxed);
    meters.loudnessRangeLu.store (t.loudnessRangeLu, relaxed);
    meters.truePeakMaxDbtp.store (t.truePeakMaxDbtp, relaxed);
    meters.targetGainDb.store (t.targetGainDb, relaxed);
    meters.truePeakActive.store (t.truePeakActive, relaxed);
    meters.roomSuppressionDb.store (t.roomSuppressionDb, relaxed);
    meters.roomT60.store (t.roomT60, relaxed);
    meters.roomT60Confidence.store (t.roomT60Confidence, relaxed);
    meters.roomActive.store (t.roomActive, relaxed);
    meters.roomAvailable.store (t.roomAvailable, relaxed);
    MeterState::raise (meters.syllableBoost, juce::jmax (0.0f, t.syllableGainMaxDb));
    MeterState::raise (meters.syllableCut, juce::jmax (0.0f, -t.syllableGainMinDb));
    if (t.nucleus)
        meters.nucleusSeen.store (true, relaxed);
    if (t.syllablesFinished > 0)
        meters.syllablesFinished.fetch_add (t.syllablesFinished, relaxed);
    meters.syllableGainDb.store (t.syllableGainDb, relaxed);
    meters.distanceGainDb.store (t.distanceGainDb, relaxed);
    meters.distanceEffort.store (t.distanceEffort, relaxed);
    meters.distanceDeficitDb.store (t.distanceDeficitDb, relaxed);
    meters.distancePinned.store (t.distancePinned, relaxed);
    meters.latencySamples.store (avda.getLatencySamples(), relaxed);
    const auto& dc = avda.getDistanceCompensator();
    if (dc.isPinned())
    {
        publishedLevel.store (dc.levelReferenceDb(), relaxed);
        publishedLevelSlow.store (dc.slowLevelReferenceDb(), relaxed);
        publishedTilt.store (dc.pinnedTiltDb(), relaxed);
        publishedDepth.store (dc.depthReferenceDb(), relaxed);
        publishedPitch.store (dc.pitchReferenceSemitones(), relaxed);
    }
    publishedPinned.store (dc.isPinned(), std::memory_order_release);
    meters.inputRmsDb.store (t.inputRmsDb, relaxed);
    meters.outputRmsDb.store (t.outputRmsDb, relaxed);
    meters.totalGainDb.store (t.totalGainDb, relaxed);
    meters.floorDb.store (t.floorDb, relaxed);
    meters.phraseLevelDb.store (t.phraseLevelDb, relaxed);
    meters.autoGainDb.store (t.autoGainDb, relaxed);
    meters.numChannels.store (juce::jmin (2, getMainBusNumInputChannels()), relaxed);
    meters.matchGainDb.store (t.matchGainDb, relaxed);
    meters.phraseGainDb.store (t.phraseGainDb, relaxed);
    MeterState::raise (meters.noiseGuardDb, t.noiseGuardDb);
    meters.smartKnowsVoice.store (t.smartKnowsVoice, relaxed);
    meters.takeInUse.store (t.takeInUse, relaxed);
    if (std::isfinite (t.deliveryRestDb))
    {
        knownDeliveryGain.store (t.deliveryRestDb, relaxed);
        knownDeliveryTarget.store (avda.getParameters().loudnessTarget, relaxed);
    }
    meters.sidechainActive.store (t.sidechainActive, relaxed);
}

void ZygoteCompProcessor::getPinnedDistanceReference (double& levelDb, double& tiltDb, double& semitones) const noexcept
{
    if (distanceCommand.load (std::memory_order_acquire) == kDistanceRestore)
    {
        levelDb = restoreLevel.load();
        tiltDb = restoreTilt.load();
        semitones = restorePitch.load();
    }
    else if (publishedPinned.load (std::memory_order_acquire))
    {
        levelDb = publishedLevel.load();
        tiltDb = publishedTilt.load();
        semitones = publishedPitch.load();
    }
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

namespace
{
    const juce::Identifier kDistanceReferenceType { "DistanceReference" };
}

void ZygoteCompProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto tree = state.copyState();
    tree.setProperty ("stateVersion", params::kStateVersion, nullptr);
    tree.removeChild (tree.getChildWithName (kDistanceReferenceType), nullptr);
    tree.removeChild (tree.getChildWithName (EditHistory::kCompareType), nullptr);
    tree.removeChild (tree.getChildWithName (TakeController::kTakeType), nullptr);
    // A/B compare (v0.4): the active slot and the stored one.
    tree.appendChild (history.saveCompareState(), nullptr);
    // The gain smart loudness had at rest, and the take that was read (v0.5).
    if (const float gain = knownDeliveryGain.load(); std::isfinite (gain))
    {
        tree.setProperty ("deliveryGain", gain, nullptr);
        tree.setProperty ("deliveryTarget", knownDeliveryTarget.load(), nullptr);
    }
    if (auto t = take.save(); t.isValid())
        tree.appendChild (t, nullptr);

    // A learned distance reference is part of the session (a restore may still be pending if no
    // audio has run since the session was loaded).
    const bool restorePending = distanceCommand.load (std::memory_order_acquire) == kDistanceRestore;
    if (restorePending || publishedPinned.load (std::memory_order_acquire))
    {
        juce::ValueTree ref (kDistanceReferenceType);
        // "levelMedium" (v0.2.1): the level reference (0.6 s over vowel nuclei); "level" is still
        // written for v0.2.0, which reads it.
        ref.setProperty ("levelMedium", restorePending ? restoreLevel.load() : publishedLevel.load(), nullptr);
        ref.setProperty ("level", restorePending ? restoreLevel.load() : publishedLevel.load(), nullptr);
        const double pitchValue = restorePending ? restorePitch.load() : publishedPitch.load();
        if (std::isfinite (pitchValue))
            ref.setProperty ("pitch", pitchValue, nullptr);
        ref.setProperty ("levelSlow", restorePending ? restoreLevelSlow.load() : publishedLevelSlow.load(), nullptr);
        // "brightness" (v0.3.1): the tilt against the K-weighted level. Up to v0.3.0 "tilt" held a
        // different measure (against the 600 Hz band), which cannot be converted.
        const double tiltValue = restorePending ? restoreTilt.load() : publishedTilt.load();
        if (std::isfinite (tiltValue))
            ref.setProperty ("brightness", tiltValue, nullptr);
        ref.setProperty ("depth", restorePending ? restoreDepth.load() : publishedDepth.load(), nullptr);
        tree.appendChild (ref, nullptr);
    }
    if (auto xml = tree.createXml())
        copyXmlToBinary (*xml, destData);
}

void ZygoteCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (state.state.getType()))
        return;

    auto tree = juce::ValueTree::fromXml (*xml);
    const auto ref = tree.getChildWithName (kDistanceReferenceType);
    tree.removeChild (ref, nullptr);
    const auto compare = tree.getChildWithName (EditHistory::kCompareType);
    tree.removeChild (compare, nullptr);
    const auto takeTree = tree.getChildWithName (TakeController::kTakeType);
    tree.removeChild (takeTree, nullptr);

    juce::StringArray present;
    for (const auto& child : tree)
        present.add (child.getProperty ("id").toString());
    state.replaceState (tree);

    // Parameters the session does not contain (it was saved by an older version) start from
    // their defaults. JUCE would otherwise keep whatever value this instance held, and a v0.1
    // session must sound exactly as it was saved: every v0.2 engine defaults to off.
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (! present.contains (ranged->getParameterID()))
                ranged->setValueNotifyingHost (ranged->getDefaultValue());

    // A/B compare and the undo steps belong to the state just loaded, like the take that was read.
    history.restoreCompareState (compare);
    take.restore (takeTree);
    knownDeliveryTarget.store ((int) tree.getProperty ("deliveryTarget", 0));
    knownDeliveryGain.store (tree.hasProperty ("deliveryGain") ? (float) (double) tree.getProperty ("deliveryGain") : std::numeric_limits<float>::quiet_NaN());
    knownDeliveryRestored.store (true, std::memory_order_release);

    // A session from before v0.4 keeps what its AUTO adapted (not Syllable and Distance).
    if ((int) tree.getProperty ("stateVersion", 1) < 4 && ! state.state.hasProperty ("autoScope"))
        state.state.setProperty ("autoScope", 1, nullptr);

    if (ref.isValid())
    {
        // A v0.2.0 session has no "levelMedium": its "levelSlow" is the same vowel-nucleus measure
        // (2 s instead of 0.6 s), while its "level" was a power envelope over every voiced frame.
        restoreLevel.store ((double) ref.getProperty ("levelMedium", ref.getProperty ("levelSlow", ref.getProperty ("level", 0.0))));
        restorePitch.store (ref.hasProperty ("pitch") ? (double) ref.getProperty ("pitch") : std::nan (""));
        restoreLevelSlow.store ((double) ref.getProperty ("levelSlow", ref.getProperty ("level", 0.0)));
        // Without "brightness" (a session from before v0.3.1) the engine learns the tilt again from the
        // voice near the pinned level.
        restoreTilt.store (ref.hasProperty ("brightness") ? (double) ref.getProperty ("brightness") : std::nan (""));
        restoreDepth.store ((double) ref.getProperty ("depth", 0.0));
        distanceCommand.store (kDistanceRestore, std::memory_order_release);
    }
    else
    {
        distanceCommand.store (kDistanceRelease, std::memory_order_release);
    }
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

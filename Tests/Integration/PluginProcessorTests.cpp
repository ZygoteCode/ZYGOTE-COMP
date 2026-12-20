// Plugin integration tests (JUCE side): layouts, parameters, state, bypass, latency,
// block-size and sample-rate behaviour of the complete processor.
#include "PluginProcessor/PluginProcessor.h"
#include "Parameters/ParameterLayout.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

namespace
{
juce::AudioBuffer<float> makeVoiceLikeNoise (int channels, int samples, juce::uint32 seed)
{
    juce::AudioBuffer<float> b (channels, samples);
    juce::Random r ((juce::int64) seed);
    for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < samples; ++i)
        {
            const float env = 0.5f * (1.0f + std::sin (2.0f * juce::MathConstants<float>::pi * 3.0f * (float) i / 48000.0f));
            b.setSample (ch, i, 0.3f * env * (r.nextFloat() * 2.0f - 1.0f));
        }
    return b;
}

void setParam (zygote::ZygoteCompProcessor& p, const char* id, float value)
{
    auto* param = p.getValueTreeState().getParameter (id);
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

juce::AudioBuffer<float> processInBlocks (zygote::ZygoteCompProcessor& p, const juce::AudioBuffer<float>& in, int block)
{
    auto out = in;
    juce::MidiBuffer midi;
    for (int offset = 0; offset < in.getNumSamples(); offset += block)
    {
        const int n = juce::jmin (block, in.getNumSamples() - offset);
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), out.getNumChannels(), offset, n);
        p.processBlock (view, midi);
    }
    return out;
}
} // namespace

TEST_CASE ("Processor supports mono and stereo, rejects mismatched layouts", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;

    juce::AudioProcessor::BusesLayout stereo, mono, mismatched;
    stereo.inputBuses.add (juce::AudioChannelSet::stereo());
    stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    mono.inputBuses.add (juce::AudioChannelSet::mono());
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    mismatched.inputBuses.add (juce::AudioChannelSet::mono());
    mismatched.outputBuses.add (juce::AudioChannelSet::stereo());

    REQUIRE (p.checkBusesLayoutSupported (stereo));
    REQUIRE (p.checkBusesLayoutSupported (mono));
    REQUIRE_FALSE (p.checkBusesLayoutSupported (mismatched));
}

TEST_CASE ("All parameters exist with stable IDs", "[plugin][parameters]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    using namespace zygote::params::id;
    for (const char* pid : { mode, amount, threshold, ratio, knee, attack, release, peakCeiling, articulation, sibilance,
                             deEss, sibilanceFreq, plosive, plosiveCut, plosiveFreq, phraseMemory, lift, sidechainHpf,
                             autoGain, character, drive, inputGain, outputGain, mix, bypass })
        REQUIRE (p.getValueTreeState().getParameter (pid) != nullptr);
    REQUIRE (p.getParameters().size() == 25);
    REQUIRE (p.getBypassParameter() == p.getValueTreeState().getParameter (bypass));
}

TEST_CASE ("Amount = 0 is bit-transparent and latency is zero", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    setParam (p, zygote::params::id::amount, 0.0f);
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);

    const auto input = makeVoiceLikeNoise (2, 48000, 1234);
    const auto out = processInBlocks (p, input, 512);
    REQUIRE (p.getLatencySamples() == 0);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < input.getNumSamples(); ++i)
            REQUIRE (out.getSample (ch, i) == input.getSample (ch, i));
}

TEST_CASE ("Host bypass parameter yields exact pass-through", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    setParam (p, zygote::params::id::bypass, 1.0f);
    p.setPlayConfigDetails (2, 2, 48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    const auto input = makeVoiceLikeNoise (2, 24000, 99);
    const auto out = processInBlocks (p, input, 256);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < input.getNumSamples(); ++i)
            REQUIRE (out.getSample (ch, i) == input.getSample (ch, i));
}

TEST_CASE ("Processor output is independent of the host block size", "[plugin][realtime]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const auto input = makeVoiceLikeNoise (2, 48000, 7);
    juce::AudioBuffer<float> reference;
    for (int block : { 512, 1, 37, 4096 })
    {
        zygote::ZygoteCompProcessor p;
        setParam (p, zygote::params::id::threshold, -36.0f);
        p.setPlayConfigDetails (2, 2, 48000.0, 4096);
        p.prepareToPlay (48000.0, 4096);
        const auto out = processInBlocks (p, input, block);
        if (reference.getNumSamples() == 0)
        {
            reference = out;
            continue;
        }
        INFO ("block " << block);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < input.getNumSamples(); ++i)
                REQUIRE (out.getSample (ch, i) == reference.getSample (ch, i));
    }
}

TEST_CASE ("Processor runs at every supported sample rate", "[plugin]")
{
    const double fs = GENERATE (44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0);
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    setParam (p, zygote::params::id::threshold, -40.0f);
    p.setPlayConfigDetails (2, 2, fs, 1024);
    p.prepareToPlay (fs, 1024);
    const auto input = makeVoiceLikeNoise (2, (int) fs, 3);
    const auto out = processInBlocks (p, input, 1024);
    bool attenuated = false;
    for (int i = 0; i < out.getNumSamples(); ++i)
    {
        REQUIRE (std::isfinite (out.getSample (0, i)));
        attenuated = attenuated || std::abs (out.getSample (0, i)) < std::abs (input.getSample (0, i)) * 0.9f;
    }
    REQUIRE (attenuated); // the compressor actually engaged
}

TEST_CASE ("State round-trips through get/setStateInformation", "[plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor a, b;
    setParam (a, zygote::params::id::outputGain, -6.5f);
    setParam (a, zygote::params::id::mode, (float) zygote::dsp::AvdaMode::Singing);
    setParam (a, zygote::params::id::sibilanceFreq, 7200.0f);

    juce::MemoryBlock blob;
    a.getStateInformation (blob);
    b.setStateInformation (blob.getData(), (int) blob.getSize());

    auto value = [&b] (const char* pid) {
        auto* p = b.getValueTreeState().getParameter (pid);
        return p->convertFrom0to1 (p->getValue());
    };
    REQUIRE_THAT (value (zygote::params::id::outputGain), Catch::Matchers::WithinAbs (-6.5, 0.01));
    REQUIRE_THAT (value (zygote::params::id::mode), Catch::Matchers::WithinAbs ((double) zygote::dsp::AvdaMode::Singing, 0.01));
    REQUIRE_THAT (value (zygote::params::id::sibilanceFreq), Catch::Matchers::WithinAbs (7200.0, 1.0));
    REQUIRE (b.getValueTreeState().copyState().getProperty ("stateVersion").isVoid() == false);
}


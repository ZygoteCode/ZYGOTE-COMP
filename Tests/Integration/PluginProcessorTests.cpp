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

/** Voiced, vowel-like material (harmonics of 150 Hz, 1/k) with a syllabic envelope: the
    syllable and distance engines only track voiced sound, which noise is not. */
juce::AudioBuffer<float> makeVowelLike (int channels, int samples)
{
    juce::AudioBuffer<float> b (channels, samples);
    for (int i = 0; i < samples; ++i)
    {
        const double t = i / 48000.0;
        double v = 0.0;
        for (int k = 1; k <= 20; ++k)
            v += std::sin (2.0 * juce::MathConstants<double>::pi * 150.0 * k * t) / k;
        const double env = 0.5 * (1.0 + std::sin (2.0 * juce::MathConstants<double>::pi * 3.0 * t));
        for (int ch = 0; ch < channels; ++ch)
            b.setSample (ch, i, (float) (0.15 * env * v));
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

    // Every layout lists both input buses (main and side-chain), as hosts do.
    juce::AudioProcessor::BusesLayout stereo, mono, mismatched;
    stereo.inputBuses.add (juce::AudioChannelSet::stereo());
    stereo.outputBuses.add (juce::AudioChannelSet::stereo());
    mono.inputBuses.add (juce::AudioChannelSet::mono());
    mono.outputBuses.add (juce::AudioChannelSet::mono());
    mismatched.inputBuses.add (juce::AudioChannelSet::mono());
    mismatched.outputBuses.add (juce::AudioChannelSet::stereo());
    for (auto* l : { &stereo, &mono, &mismatched })
        l->inputBuses.add (juce::AudioChannelSet::disabled());

    REQUIRE (p.checkBusesLayoutSupported (stereo));
    REQUIRE (p.checkBusesLayoutSupported (mono));
    REQUIRE_FALSE (p.checkBusesLayoutSupported (mismatched));

    // v0.4: optional side-chain bus, off, mono or stereo.
    for (const auto& key : { juce::AudioChannelSet::mono(), juce::AudioChannelSet::stereo() })
    {
        auto withKey = mono;
        withKey.inputBuses.getReference (1) = key;
        REQUIRE (p.checkBusesLayoutSupported (withKey));
    }
    auto surroundKey = stereo;
    surroundKey.inputBuses.getReference (1) = juce::AudioChannelSet::create5point1();
    REQUIRE_FALSE (p.checkBusesLayoutSupported (surroundKey));
}

TEST_CASE ("All parameters exist with stable IDs", "[plugin][parameters]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    using namespace zygote::params::id;
    for (const char* pid : { mode, amount, threshold, ratio, knee, attack, release, peakCeiling, articulation, sibilance,
                             deEss, sibilanceFreq, plosive, plosiveCut, plosiveFreq, phraseMemory, lift, sidechainHpf,
                             autoGain, character, drive, inputGain, outputGain, mix, bypass,
                             syllable, syllableTarget, syllableMaxBoost, syllableMaxCut, syllableSpeed, syllableSensitivity,
                             syllableContext, syllableTolerance, distance, distanceMaxGain, distanceResponse, distanceGuard,
                             proximityRestore, lookahead, breath, room, loudnessTarget, truePeak, truePeakCeiling,
                             delta, bypassMatch, externalSidechain, loudness, noiseGuard, useTake })
        REQUIRE (p.getValueTreeState().getParameter (pid) != nullptr);
    REQUIRE (p.getParameters().size() == 50);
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


TEST_CASE ("Sessions saved before v0.2 load with every new engine off", "[plugin][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor a, b;
    setParam (a, zygote::params::id::outputGain, -3.0f);
    juce::MemoryBlock blob;
    a.getStateInformation (blob);

    // Turn the blob into a v0.1-style state: no v0.2 parameters, state version 1.
    auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
    REQUIRE (xml != nullptr);
    auto tree = juce::ValueTree::fromXml (*xml);
    tree.setProperty ("stateVersion", 1, nullptr);
    for (int i = tree.getNumChildren(); --i >= 0;)
    {
        const auto id = tree.getChild (i).getProperty ("id").toString();
        if (id.startsWith ("syllable") || id.startsWith ("distance") || id == "proximityRestore" || id == "lookahead"
            || id == "breath" || id == "room" || id == "loudnessTarget" || id.startsWith ("truePeak"))
            tree.removeChild (i, nullptr);
    }
    juce::MemoryBlock v1;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), v1);

    // Instance b currently has the new engines on: loading the old session must switch them off.
    setParam (b, zygote::params::id::syllable, 0.8f);
    setParam (b, zygote::params::id::distance, 0.7f);
    setParam (b, zygote::params::id::lookahead, 3.0f);
    setParam (b, zygote::params::id::breath, 12.0f);
    setParam (b, zygote::params::id::room, 0.5f);
    setParam (b, zygote::params::id::loudnessTarget, 3.0f);
    setParam (b, zygote::params::id::truePeak, 1.0f);
    b.setStateInformation (v1.getData(), (int) v1.getSize());
    auto value = [&b] (const char* pid) {
        auto* p = b.getValueTreeState().getParameter (pid);
        return p->convertFrom0to1 (p->getValue());
    };
    CHECK (value (zygote::params::id::syllable) == 0.0f);
    CHECK (value (zygote::params::id::distance) == 0.0f);
    CHECK (value (zygote::params::id::lookahead) == 0.0f);
    CHECK (value (zygote::params::id::breath) == 0.0f);
    CHECK (value (zygote::params::id::room) == 0.0f);
    CHECK (value (zygote::params::id::loudnessTarget) == 0.0f);
    CHECK (value (zygote::params::id::truePeak) == 0.0f);
    CHECK_THAT (value (zygote::params::id::truePeakCeiling), Catch::Matchers::WithinAbs (-1.0, 0.01));
    CHECK_THAT (value (zygote::params::id::outputGain), Catch::Matchers::WithinAbs (-3.0, 0.01));
}

TEST_CASE ("The lookahead is reported to the host as latency", "[plugin][latency]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    setParam (p, zygote::params::id::lookahead, 3.0f); // 20 ms
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    CHECK (p.getLatencySamples() == 960);

    // While running, the audio thread publishes the new value for the message thread.
    setParam (p, zygote::params::id::lookahead, 5.0f); // 40 ms
    juce::AudioBuffer<float> buffer (2, 512);
    buffer.clear();
    juce::MidiBuffer midi;
    p.processBlock (buffer, midi);
    CHECK (p.getMeters().latencySamples.load() == 1920);

    // Host bypass through processBlockBypassed keeps the latency: the input comes out delayed.
    setParam (p, zygote::params::id::lookahead, 3.0f);
    p.prepareToPlay (48000.0, 512);
    auto input = makeVoiceLikeNoise (2, 9600, 5);
    auto out = input;
    for (int offset = 0; offset < out.getNumSamples(); offset += 480)
    {
        juce::AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, offset, 480);
        p.processBlockBypassed (view, midi);
    }
    for (int i = 4800; i < 9600; ++i) // after the bypass crossfade
        REQUIRE (out.getSample (0, i) == input.getSample (0, i - 960));
}

TEST_CASE ("A learned distance reference is saved and restored with the session", "[plugin][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor a;
    setParam (a, zygote::params::id::distance, 1.0f);
    a.setPlayConfigDetails (2, 2, 48000.0, 480);
    a.prepareToPlay (48000.0, 480);
    processInBlocks (a, makeVowelLike (2, 96000), 480);
    a.requestDistanceLearn();
    processInBlocks (a, makeVowelLike (2, 4800), 480);
    REQUIRE (a.takeDistanceLearnResult() == 1);
    REQUIRE (a.getMeters().distancePinned.load());

    juce::MemoryBlock blob;
    a.getStateInformation (blob);
    auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
    REQUIRE (xml != nullptr);
    REQUIRE (xml->getChildByName ("DistanceReference") != nullptr);

    zygote::ZygoteCompProcessor b;
    b.setStateInformation (blob.getData(), (int) blob.getSize());
    // Saving again before any audio has run keeps the pending reference.
    juce::MemoryBlock again;
    b.getStateInformation (again);
    auto xml2 = juce::AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
    REQUIRE (xml2->getChildByName ("DistanceReference") != nullptr);

    b.setPlayConfigDetails (2, 2, 48000.0, 480);
    b.prepareToPlay (48000.0, 480);
    processInBlocks (b, makeVoiceLikeNoise (2, 960, 13), 480);
    CHECK (b.getMeters().distancePinned.load());

    b.requestDistanceRelease();
    processInBlocks (b, makeVoiceLikeNoise (2, 960, 14), 480);
    CHECK_FALSE (b.getMeters().distancePinned.load());
}

TEST_CASE ("A distance reference saved by v0.2.0 is migrated", "[plugin][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor a;
    juce::MemoryBlock blob;
    a.getStateInformation (blob);
    auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
    REQUIRE (xml != nullptr);
    REQUIRE (xml->getChildByName ("DistanceReference") == nullptr);
    auto* old = xml->createNewChildElement ("DistanceReference"); // v0.2.0: no levelMedium, no pitch
    old->setAttribute ("level", -30.0);
    old->setAttribute ("levelSlow", -24.0);
    old->setAttribute ("tilt", -27.0);
    old->setAttribute ("depth", 9.0);
    juce::MemoryBlock session;
    juce::AudioProcessor::copyXmlToBinary (*xml, session);

    zygote::ZygoteCompProcessor b;
    b.setStateInformation (session.getData(), (int) session.getSize());
    juce::MemoryBlock again;
    b.getStateInformation (again);
    auto xml2 = juce::AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
    REQUIRE (xml2 != nullptr);
    const auto* ref = xml2->getChildByName ("DistanceReference");
    REQUIRE (ref != nullptr);
    // The v0.2.1 level reference is the vowel-nucleus level: v0.2.0's "levelSlow".
    CHECK_THAT (ref->getDoubleAttribute ("levelMedium"), Catch::Matchers::WithinAbs (-24.0, 1.0e-9));
    CHECK_THAT (ref->getDoubleAttribute ("levelSlow"), Catch::Matchers::WithinAbs (-24.0, 1.0e-9));
    CHECK_THAT (ref->getDoubleAttribute ("depth"), Catch::Matchers::WithinAbs (9.0, 1.0e-9));
    // The tilt of v0.2 and v0.3.0 is another measure: it is not carried over (the engine learns the
    // new one near the pinned level), and there is no pitch reference until the next Learn.
    CHECK_FALSE (ref->hasAttribute ("tilt"));
    CHECK_FALSE (ref->hasAttribute ("brightness"));
    CHECK_FALSE (ref->hasAttribute ("pitch"));
}

//==================================================================================================
// v0.4: monitoring (delta, loudness-matched bypass) and the external side-chain.
namespace
{
double rmsOf (const juce::AudioBuffer<float>& b, int start, int count)
{
    double sum = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = start; i < start + count; ++i)
            sum += (double) b.getSample (ch, i) * b.getSample (ch, i);
    return std::sqrt (sum / ((double) count * b.getNumChannels()));
}
} // namespace

TEST_CASE ("Delta outputs the processed signal minus the original", "[plugin][monitoring]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    const auto input = makeVowelLike (2, 48000);
    juce::AudioBuffer<float> outs[2];
    for (int run = 0; run < 2; ++run)
    {
        zygote::ZygoteCompProcessor p;
        setParam (p, zygote::params::id::threshold, -30.0f);
        setParam (p, zygote::params::id::outputGain, 3.0f);
        setParam (p, zygote::params::id::delta, run == 1 ? 1.0f : 0.0f);
        p.setPlayConfigDetails (2, 2, 48000.0, 512);
        p.prepareToPlay (48000.0, 512);
        outs[run] = processInBlocks (p, input, 512);
    }
    // The processing is identical (delta only changes the output); the crossfade lasts 20 ms.
    REQUIRE (rmsOf (outs[0], 2400, 45000) > 0.01);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 2400; i < input.getNumSamples(); ++i)
            REQUIRE_THAT (outs[1].getSample (ch, i),
                          Catch::Matchers::WithinAbs (outs[0].getSample (ch, i) - input.getSample (ch, i), 1.0e-6));
}

TEST_CASE ("Matched bypass plays the original at the loudness of the processed signal", "[plugin][monitoring]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    // A pure gain change: amount 0 (no dynamics), +6 dB output gain.
    setParam (p, zygote::params::id::amount, 0.0f);
    setParam (p, zygote::params::id::outputGain, 6.0f);
    setParam (p, zygote::params::id::bypassMatch, 1.0f);
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    const auto input = makeVowelLike (2, 6 * 48000);
    juce::AudioBuffer<float> first (2, 3 * 48000), second (2, 3 * 48000);
    for (int ch = 0; ch < 2; ++ch)
    {
        first.copyFrom (ch, 0, input, ch, 0, 3 * 48000);
        second.copyFrom (ch, 0, input, ch, 3 * 48000, 3 * 48000);
    }
    processInBlocks (p, first, 512);           // measures while processing
    setParam (p, zygote::params::id::bypass, 1.0f);
    const auto out = processInBlocks (p, second, 512);
    const double ratioDb = 20.0 * std::log10 (rmsOf (out, 48000, 2 * 48000) / rmsOf (second, 48000, 2 * 48000));
    REQUIRE_THAT (ratioDb, Catch::Matchers::WithinAbs (6.0, 0.3));

    // Off again: the gain returns to unity (0.1 s time constant) and the bypass is exact again.
    setParam (p, zygote::params::id::bypassMatch, 0.0f);
    const auto exact = processInBlocks (p, second, 512);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 120000; i < second.getNumSamples(); ++i)
            REQUIRE (exact.getSample (ch, i) == second.getSample (ch, i));
}

TEST_CASE ("The external key drives the leveler only when asked for", "[plugin][sidechain]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (juce::AudioChannelSet::stereo());
    layout.inputBuses.add (juce::AudioChannelSet::stereo());
    layout.outputBuses.add (juce::AudioChannelSet::stereo());

    const auto voice = makeVowelLike (2, 3 * 48000);
    auto render = [&] (bool external, float keyGain) {
        zygote::ZygoteCompProcessor p;
        REQUIRE (p.setBusesLayout (layout));
        setParam (p, zygote::params::id::threshold, -30.0f);
        setParam (p, zygote::params::id::externalSidechain, external ? 1.0f : 0.0f);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> io (4, voice.getNumSamples());
        for (int ch = 0; ch < 2; ++ch)
        {
            io.copyFrom (ch, 0, voice, ch, 0, voice.getNumSamples());
            io.copyFrom (ch + 2, 0, voice, ch, 0, voice.getNumSamples());
            io.applyGain (ch + 2, 0, voice.getNumSamples(), keyGain);
        }
        juce::MidiBuffer midi;
        for (int offset = 0; offset < io.getNumSamples(); offset += 512)
        {
            const int n = juce::jmin (512, io.getNumSamples() - offset);
            juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), 4, offset, n);
            p.processBlock (view, midi);
        }
        juce::AudioBuffer<float> out (2, io.getNumSamples());
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, 0, io, ch, 0, io.getNumSamples());
        return out;
    };
    const auto internal = render (false, 1.0f);
    const auto internalIgnoringKey = render (false, 4.0f);
    const auto loudKey = render (true, 4.0f);   // key 12 dB louder than the voice
    const auto silentKey = render (true, 0.0f); // key without signal: no downward leveling
    // Switched off, the key is ignored exactly.
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < voice.getNumSamples(); ++i)
            REQUIRE (internalIgnoringKey.getSample (ch, i) == internal.getSample (ch, i));
    const int s = 48000, n = 2 * 48000;
    REQUIRE (rmsOf (loudKey, s, n) < rmsOf (internal, s, n) * 0.7);
    REQUIRE (rmsOf (silentKey, s, n) > rmsOf (internal, s, n) * 1.2);
}

//==================================================================================================
// v0.4: undo / redo and A/B compare.
namespace
{
void gesture (zygote::ZygoteCompProcessor& p, const char* id, float value)
{
    auto* param = p.getValueTreeState().getParameter (id);
    REQUIRE (param != nullptr);
    param->beginChangeGesture();
    param->setValueNotifyingHost (param->convertTo0to1 (value));
    param->endChangeGesture();
}

float valueOf (zygote::ZygoteCompProcessor& p, const char* id)
{
    return p.getValueTreeState().getRawParameterValue (id)->load();
}
} // namespace

TEST_CASE ("Undo and redo restore the user's edits, one step per action", "[plugin][history]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    auto& h = p.getEditHistory();
    using namespace zygote::params::id;
    const float t0 = valueOf (p, threshold);
    REQUIRE_FALSE (h.canUndo());

    gesture (p, threshold, -31.0f);
    gesture (p, ratio, 6.0f);
    REQUIRE (h.getNumUndoSteps() == 2);

    // Automation (no gesture) and the monitoring switches are not steps.
    setParam (p, knee, 9.0f);
    gesture (p, bypass, 1.0f);
    gesture (p, delta, 1.0f);
    REQUIRE (h.getNumUndoSteps() == 2);

    // A compound action is one step, whatever it changes.
    h.beginAction();
    setParam (p, attack, 25.0f);
    setParam (p, release, 300.0f);
    gesture (p, mix, 0.8f);
    h.endAction();
    REQUIRE (h.getNumUndoSteps() == 3);

    // Ignored scope (the AUTO adaptation).
    {
        const zygote::EditHistory::ScopedIgnore ignore (&h);
        gesture (p, lift, 4.0f);
    }
    REQUIRE (h.getNumUndoSteps() == 3);

    REQUIRE (h.undo());
    REQUIRE_THAT (valueOf (p, attack), Catch::Matchers::WithinAbs (p.getValueTreeState().getParameter (attack)->convertFrom0to1 (p.getValueTreeState().getParameter (attack)->getDefaultValue()), 1.0e-3));
    REQUIRE_THAT (valueOf (p, mix), Catch::Matchers::WithinAbs (1.0, 1.0e-3));
    REQUIRE (h.undo());
    REQUIRE (h.undo());
    REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (t0, 1.0e-3));
    REQUIRE_FALSE (h.canUndo());
    // Parameters no step touched stay as they are.
    REQUIRE_THAT (valueOf (p, knee), Catch::Matchers::WithinAbs (9.0, 1.0e-3));
    REQUIRE (valueOf (p, bypass) > 0.5f);

    REQUIRE (h.redo());
    REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (-31.0, 1.0e-3));
    REQUIRE (h.redo());
    REQUIRE (h.redo());
    REQUIRE_THAT (valueOf (p, release), Catch::Matchers::WithinAbs (300.0, 1.0e-3));
    REQUIRE_FALSE (h.canRedo());

    // A new edit after an undo drops the redo branch.
    REQUIRE (h.undo());
    gesture (p, ratio, 2.0f);
    REQUIRE_FALSE (h.canRedo());
}

TEST_CASE ("A/B compare keeps two settings and leaves the session settings alone", "[plugin][history]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    using namespace zygote::params::id;
    juce::MemoryBlock saved;
    {
        zygote::ZygoteCompProcessor p;
        auto& h = p.getEditHistory();
        gesture (p, threshold, -20.0f);
        REQUIRE (h.getActiveSlot() == 0);
        h.selectSlot (1); // B starts as a copy of A
        REQUIRE (h.getActiveSlot() == 1);
        REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (-20.0, 1.0e-3));
        gesture (p, threshold, -36.0f);
        gesture (p, lookahead, 3.0f); // shared: not part of a slot
        h.selectSlot (0);
        REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (-20.0, 1.0e-3));
        REQUIRE_THAT (valueOf (p, lookahead), Catch::Matchers::WithinAbs (3.0, 1.0e-3));
        h.selectSlot (1);
        REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (-36.0, 1.0e-3));

        // A switch is one undoable step.
        REQUIRE (h.undo());
        REQUIRE (h.getActiveSlot() == 0);
        REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (-20.0, 1.0e-3));
        REQUIRE (h.redo());
        REQUIRE (h.getActiveSlot() == 1);
        REQUIRE_THAT (valueOf (p, threshold), Catch::Matchers::WithinAbs (-36.0, 1.0e-3));

        p.getStateInformation (saved);
    }
    // Both slots are part of the session.
    zygote::ZygoteCompProcessor q;
    gesture (q, ratio, 8.0f);
    q.setStateInformation (saved.getData(), (int) saved.getSize());
    auto& h = q.getEditHistory();
    REQUIRE_FALSE (h.canUndo()); // the steps belonged to the other state
    REQUIRE (h.getActiveSlot() == 1);
    REQUIRE_THAT (valueOf (q, threshold), Catch::Matchers::WithinAbs (-36.0, 1.0e-3));
    h.selectSlot (0);
    REQUIRE_THAT (valueOf (q, threshold), Catch::Matchers::WithinAbs (-20.0, 1.0e-3));
    h.copyToOtherSlot();
    h.selectSlot (1);
    REQUIRE_THAT (valueOf (q, threshold), Catch::Matchers::WithinAbs (-20.0, 1.0e-3));
}

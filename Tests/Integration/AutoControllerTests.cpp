// AUTO mode controller on the real processor: learning, hysteresis, manual override, reset.
#include "PluginProcessor/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>

namespace
{
void feedVoice (zygote::ZygoteCompProcessor& p, double seconds)
{
    const double fs = 48000.0;
    const int block = 480;
    juce::AudioBuffer<float> b (2, block);
    juce::MidiBuffer midi;
    double phase = 0.0;
    for (int n = 0; n < (int) (seconds * fs / block); ++n)
    {
        for (int i = 0; i < block; ++i)
        {
            const double t = (n * block + i) / fs;
            phase += 2.0 * juce::MathConstants<double>::pi * 150.0 / fs;
            double v = 0.0;
            for (int k = 1; k < 20; ++k)
                v += std::sin (k * phase) / k;
            const double phrase = 0.15 * (1.0 + 0.7 * std::sin (t * 0.9)); // slow phrase dynamics
            v *= phrase * (std::fmod (t, 0.5) < 0.38 ? 1.0 : 0.01);
            b.setSample (0, i, (float) v);
            b.setSample (1, i, (float) v);
        }
        p.processBlock (b, midi);
    }
}

float value (zygote::ZygoteCompProcessor& p, const char* id)
{
    auto* param = p.getValueTreeState().getParameter (id);
    return param->convertFrom0to1 (param->getValue());
}

void setValue (zygote::ZygoteCompProcessor& p, const char* id, float v)
{
    auto* param = p.getValueTreeState().getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}
} // namespace

TEST_CASE ("AUTO learns, applies with hysteresis, respects overrides and resets", "[auto][plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& autoCtl = p.getAutoController();

    // Disabled: nothing changes even with plenty of statistics.
    feedVoice (p, 25.0);
    const float thresholdBefore = value (p, zygote::params::id::threshold);
    autoCtl.update();
    REQUIRE (value (p, zygote::params::id::threshold) == thresholdBefore);
    REQUIRE (autoCtl.getLastRecommendation().confidence >= 0.5);

    // Enabled: the recommendation is applied.
    autoCtl.setEnabled (true);
    autoCtl.update();
    const float applied = value (p, zygote::params::id::threshold);
    REQUIRE (std::abs (applied - (float) autoCtl.getLastRecommendation().parameters.thresholdDb) < 0.05f);

    // Hysteresis: a second update with the same statistics writes nothing new.
    autoCtl.update();
    REQUIRE (value (p, zygote::params::id::threshold) == applied);

    // Manual override: the user's value survives further updates.
    setValue (p, zygote::params::id::threshold, -12.0f);
    feedVoice (p, 2.0);
    autoCtl.update();
    REQUIRE (std::abs (value (p, zygote::params::id::threshold) + 12.0f) < 0.02f);
    REQUIRE (autoCtl.isOverridden (zygote::params::id::threshold));

    // Reset to recommended clears the override and applies the recommendation again.
    autoCtl.resetToRecommended();
    REQUIRE_FALSE (autoCtl.isOverridden (zygote::params::id::threshold));
    REQUIRE (std::abs (value (p, zygote::params::id::threshold) - (float) autoCtl.getLastRecommendation().parameters.thresholdDb) < 0.05f);
}

TEST_CASE ("Restarting the analysis clears the statistics on the audio thread", "[auto][plugin]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    feedVoice (p, 12.0);
    p.getAutoController().update();
    REQUIRE (p.getAutoController().getLastRecommendation().confidence > 0.2);
    p.getAutoController().restartAnalysis();
    feedVoice (p, 0.6); // the next blocks perform the reset and publish
    p.getAutoController().update();
    REQUIRE (p.getAutoController().getLastRecommendation().confidence < 0.05);
}

TEST_CASE ("AUTO adapts Syllable and Distance only outside sessions saved before v0.4", "[auto][state]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    {
        zygote::ZygoteCompProcessor fresh;
        REQUIRE (fresh.getAutoController().getScope() == 2);
    }
    // A v0.3 session with AUTO on keeps the v0.3 scope until AUTO is switched on again.
    zygote::ZygoteCompProcessor p;
    auto tree = p.getValueTreeState().copyState();
    tree.setProperty ("stateVersion", 3, nullptr);
    tree.setProperty ("autoEnabled", true, nullptr);
    tree.removeProperty ("autoScope", nullptr);
    juce::MemoryBlock data;
    if (auto xml = tree.createXml())
        juce::AudioProcessor::copyXmlToBinary (*xml, data);
    p.setStateInformation (data.getData(), (int) data.getSize());
    REQUIRE (p.getAutoController().isEnabled());
    REQUIRE (p.getAutoController().getScope() == 1);
    p.getAutoController().setEnabled (false);
    p.getAutoController().setEnabled (true);
    REQUIRE (p.getAutoController().getScope() == 2);
}

// Preset system and factory library regression (docs/MEASUREMENT_PROTOCOL.md section 6).
#include "PluginProcessor/PluginProcessor.h"
#include "Presets/PresetManager.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <set>

namespace
{
/** RAII temporary folder for user presets, so tests never touch the real Documents folder. */
struct TempPresetRoot
{
    juce::File dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("zygote_preset_tests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    TempPresetRoot()
    {
        dir.createDirectory();
        zygote::presets::PresetManager::setRootDirectoryOverride (dir);
    }
    ~TempPresetRoot()
    {
        zygote::presets::PresetManager::setRootDirectoryOverride ({});
        dir.deleteRecursively();
    }
};

/** 3 s of vocal-like material: syllables with a sibilant-like burst and a low pop. */
juce::AudioBuffer<float> material (double fs)
{
    const int n = (int) (3.0 * fs);
    juce::AudioBuffer<float> b (2, n);
    juce::Random rng (5);
    double phase = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        phase += 2.0 * juce::MathConstants<double>::pi * 170.0 / fs;
        double v = 0.0;
        for (int k = 1; k < 18; ++k)
            v += std::sin (k * phase) / k;
        v *= 0.2 * (0.6 + 0.4 * std::sin (t * 7.0)) * (std::fmod (t, 0.6) < 0.45 ? 1.0 : 0.02);
        if (std::fmod (t, 1.0) > 0.9)
            v += 0.08 * (rng.nextFloat() * 2.0f - 1.0f);
        if (std::fmod (t + 0.3, 1.5) < 0.04)
            v += 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 40.0 * std::fmod (t + 0.3, 1.5));
        b.setSample (0, i, (float) v);
        b.setSample (1, i, (float) v);
    }
    return b;
}

double rmsDb (const juce::AudioBuffer<float>& b)
{
    double s = 0.0;
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < b.getNumSamples(); ++i)
            s += (double) b.getSample (c, i) * b.getSample (c, i);
    return 10.0 * std::log10 (std::max (s / (b.getNumChannels() * b.getNumSamples()), 1e-20));
}

juce::AudioBuffer<float> renderWithPreset (int index, float& maxGrBroadband)
{
    zygote::ZygoteCompProcessor p;
    REQUIRE (p.getPresetManager().load (index));
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    p.prepareToPlay (48000.0, 512);
    auto buffer = material (48000.0);
    juce::MidiBuffer midi;
    maxGrBroadband = 0.0f;
    auto& meters = const_cast<zygote::MeterState&> (p.getMeters());
    for (int offset = 0; offset < buffer.getNumSamples(); offset += 512)
    {
        const int len = juce::jmin (512, buffer.getNumSamples() - offset);
        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), 2, offset, len);
        p.processBlock (view, midi);
        maxGrBroadband = juce::jmax (maxGrBroadband, zygote::MeterState::take (meters.grBroadband));
    }
    return buffer;
}
} // namespace

TEST_CASE ("Factory library: at least 100 valid, uniquely named presets in every category", "[presets]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot temp;
    zygote::ZygoteCompProcessor p;
    const auto& list = p.getPresetManager().getPresets();
    REQUIRE (list.size() >= 100);
    std::set<juce::String> names, categories;
    for (const auto& preset : list)
    {
        REQUIRE (preset.factory);
        REQUIRE (names.insert (preset.name).second);
        categories.insert (preset.category);
        REQUIRE (preset.description.isNotEmpty());
        REQUIRE (preset.intendedSource.isNotEmpty());
        REQUIRE (preset.intendedResult.isNotEmpty());
        REQUIRE (preset.limitations.isNotEmpty());
    }
    for (const char* c : { "Spoken Voice", "Singing", "Microphone and Recording", "Dynamic Problems", "Creative Processing" })
        REQUIRE (categories.count (c) == 1);
}

TEST_CASE ("Every factory preset renders finite, bounded, plausible and deterministic audio", "[presets][regression]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot temp;
    zygote::ZygoteCompProcessor probe;
    const auto& list = probe.getPresetManager().getPresets();
    const double inputRms = rmsDb (material (48000.0));
    for (int i = 0; i < (int) list.size(); ++i)
    {
        INFO ("preset " << list[(size_t) i].name);
        float maxGr = 0.0f, maxGr2 = 0.0f;
        const auto a = renderWithPreset (i, maxGr);
        const auto b = renderWithPreset (i, maxGr2);
        for (int c = 0; c < 2; ++c)
            for (int s = 0; s < a.getNumSamples(); ++s)
            {
                REQUIRE (std::isfinite (a.getSample (c, s)));
                REQUIRE (a.getSample (c, s) == b.getSample (c, s)); // reproducible bit for bit
            }
        CHECK (maxGr <= 30.0f + 1e-3f);
        const double outRms = rmsDb (a);
        CHECK (outRms > inputRms - 18.0); // a preset must not leave the voice unusably quiet...
        CHECK (outRms < inputRms + 18.0); // ...or dangerously loud on typical material
    }
}

TEST_CASE ("User presets: save, rename, duplicate, favourite and delete", "[presets]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    TempPresetRoot temp;
    zygote::ZygoteCompProcessor p;
    auto& pm = p.getPresetManager();
    const auto factoryCount = pm.getPresets().size();

    auto* thr = p.getValueTreeState().getParameter (zygote::params::id::threshold);
    thr->setValueNotifyingHost (thr->convertTo0to1 (-31.5f));
    REQUIRE (pm.saveUser ("My Voice", "User", "test").wasOk());
    REQUIRE (pm.getPresets().size() == factoryCount + 1);
    REQUIRE (pm.getCurrentName() == "My Voice");
    const int mine = pm.getCurrentIndex();
    REQUIRE (mine >= 0);
    REQUIRE_FALSE (pm.getPresets()[(size_t) mine].factory);

    // Change the parameter, reload the preset: the saved value comes back.
    thr->setValueNotifyingHost (thr->convertTo0to1 (-10.0f));
    REQUIRE (pm.load (mine));
    REQUIRE (std::abs (thr->convertFrom0to1 (thr->getValue()) + 31.5f) < 0.02f);

    pm.toggleFavourite (mine);
    REQUIRE (pm.isFavourite (mine));
    REQUIRE (pm.renameUser (mine, "Renamed Voice").wasOk());
    const int renamed = pm.getCurrentIndex();
    REQUIRE (pm.getCurrentName() == "Renamed Voice");
    REQUIRE (pm.isFavourite (renamed));

    REQUIRE (pm.duplicate (renamed).wasOk());
    REQUIRE (pm.getPresets().size() == factoryCount + 2);

    REQUIRE (pm.deleteUser (renamed).wasOk());
    REQUIRE (pm.getPresets().size() == factoryCount + 1);
    REQUIRE (pm.deleteUser (0).failed()); // factory presets cannot be deleted
}

TEST_CASE ("Malformed preset text is rejected with a reason", "[presets]")
{
    zygote::presets::PresetInfo info;
    juce::var params;
    REQUIRE (zygote::presets::PresetManager::parse ("not json", info, params).failed());
    REQUIRE (zygote::presets::PresetManager::parse ("{\"schema\":\"other\"}", info, params).failed());
    REQUIRE (zygote::presets::PresetManager::parse (
                 "{\"schema\":\"zygote-comp-preset\",\"schemaVersion\":99,\"name\":\"x\",\"parameters\":{}}", info, params)
                 .failed());
    REQUIRE (zygote::presets::PresetManager::parse (
                 "{\"schema\":\"zygote-comp-preset\",\"schemaVersion\":1,\"name\":\"x\",\"parameters\":{\"ratio\":2}}", info, params)
                 .wasOk());
}

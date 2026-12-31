#pragma once

#include "UI/Theme.h"

#include <array>

namespace zygote::ui
{
/** Vertical level meter (one or two channels, dBFS, peak with hold) or gain-reduction meter
    (bar growing downwards). Ballistics: instantaneous rise, 24 dB/s fall, 1.5 s peak hold. */
class LevelMeter final : public juce::Component
{
public:
    enum class Kind
    {
        Level,
        GainReduction
    };

    LevelMeter (const juce::String& title, Kind kind);

    /** Level: linear peaks per channel. Gain reduction: dB (>= 0) in left, right ignored. */
    void push (float left, float right, int numChannels, float dtSeconds);
    void paint (juce::Graphics&) override;

private:
    float dbToY (float db, juce::Rectangle<float> r) const;

    juce::String title;
    Kind kind;
    int channels = 2;
    std::array<float, 2> display { -120.0f, -120.0f }, hold { -120.0f, -120.0f }, holdTimer { 0.0f, 0.0f };
};

/** Scrolling history of input/output level and of each AVDA gain contribution. */
class DynamicsView final : public juce::Component
{
public:
    struct Frame
    {
        float inDb = -120.0f, outDb = -120.0f;
        float grLeveler = 0.0f, grPeak = 0.0f, grSibilance = 0.0f, grPlosive = 0.0f, lift = 0.0f;
        float syllableBoost = 0.0f, syllableCut = 0.0f; // H, both >= 0
        float distanceGain = 0.0f;                     // I, >= 0
        float phraseGain = 0.0f;                       // smart loudness around its gain at rest, both signs
        bool loudnessOn = false;
    };

    DynamicsView();
    void push (const Frame& f);
    void paint (juce::Graphics&) override;

private:
    static constexpr int kCapacity = 2048;
    std::array<Frame, kCapacity> ring {};
    int writePos = 0, count = 0;
};

/** Row of status indicators showing what the adaptive engines are doing right now. */
class EngineStatus final : public juce::Component
{
public:
    struct State
    {
        bool voiceActive = false;
        float articulation = 0.0f, sibilance = 0.0f, plosive = 0.0f;
        float syllable = 0.0f;   // 1 on a syllable nucleus or a finished syllable
        float distance = 0.0f;   // 0..1, distance gain relative to 6 dB
        float phraseLevelDb = -120.0f, floorDb = -120.0f, autoGainDb = 0.0f;
        float distanceGainDb = 0.0f;
        bool autoGainOn = false, distanceOn = false, distancePinned = false, takeInUse = false;
        int latencySamples = 0;
        double sampleRate = 48000.0;
        juce::String autoText;
    };

    EngineStatus();
    void setState (const State& s);
    void paint (juce::Graphics&) override;

private:
    State state;
    std::array<float, 6> glow {};
};

} // namespace zygote::ui

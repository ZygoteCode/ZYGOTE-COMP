#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "UI/Controls.h"
#include "UI/Meters.h"
#include "UI/PresetBar.h"
#include "UI/ZygoteLookAndFeel.h"

namespace zygote
{
class ZygoteCompProcessor;

/** ZYGOTE COMP editor: meters, dynamics view with separate AVDA contributions, engine status,
    main controls and a collapsible advanced section. Reads meters lock-free at 50 Hz. */
class ZygoteCompEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ZygoteCompEditor (ZygoteCompProcessor&);
    ~ZygoteCompEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Pulls the latest meter values from the processor (called by the 50 Hz timer; public so
        that the offline UI snapshot tool can drive it deterministically). */
    void refreshFromProcessor();

private:
    void timerCallback() override { refreshFromProcessor(); }
    void setAdvancedVisible (bool visible);

    ZygoteCompProcessor& processor;
    ui::ZygoteLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 600 };

    ui::ModeSelector modeSelector;
    ui::PresetBar presetBar;
    int refreshCounter = 0;
    ui::LevelMeter inputMeter { "IN", ui::LevelMeter::Kind::Level };
    ui::LevelMeter outputMeter { "OUT", ui::LevelMeter::Kind::Level };
    ui::LevelMeter grMeter { "GR", ui::LevelMeter::Kind::GainReduction };
    ui::DynamicsView dynamicsView;
    ui::EngineStatus engineStatus;

    ui::Knob inputGain, outputGain, threshold, amount, attack, release, mix;
    ui::Knob ratio, knee, ceiling, articulation, sibilance, deEss, sibFreq, plosive, plosiveCut, plosiveFreq, memory, lift, hpf;
    ui::Toggle bypass, autoGain;
    juce::TextButton advancedButton { "ADVANCED" };
    juce::TextButton autoButton { "AUTO" }, recommendButton { "APPLY RECOMMENDED" };
    juce::Slider autoAmountSlider;
    juce::Label autoAmountLabel;
    juce::ComboBox characterBox;
    juce::Label characterLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> characterAttachment;
    ui::Knob drive;
    bool advancedVisible = true;

    juce::Rectangle<int> headerArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZygoteCompEditor)
};

} // namespace zygote

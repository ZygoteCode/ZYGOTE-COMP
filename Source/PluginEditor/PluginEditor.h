#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "UI/AssistantPanel.h"
#include "UI/Controls.h"
#include "UI/Meters.h"
#include "UI/PresetBar.h"
#include "UI/TakePanel.h"
#include "UI/ZygoteLookAndFeel.h"

namespace zygote
{
class ZygoteCompProcessor;

/** ZYGOTE COMP editor: meters, dynamics view with separate AVDA contributions, engine status,
    main controls and a collapsible advanced section with six pages (dynamics, syllable,
    distance, delivery, take, assistant). Reads meters lock-free at 50 Hz. */
class ZygoteCompEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ZygoteCompEditor (ZygoteCompProcessor&);
    ~ZygoteCompEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    /** Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z or Ctrl/Cmd+Y redo. */
    bool keyPressed (const juce::KeyPress&) override;

    /** Pulls the latest meter values from the processor (called by the 50 Hz timer; public so
        that the offline UI snapshot tool can drive it deterministically). */
    void refreshFromProcessor();

    enum class Page
    {
        Dynamics = 0,
        Syllable,
        Distance,
        Delivery,
        Take,
        Assistant
    };
    static constexpr int kNumPages = 6;
    /** Shows one page of the advanced section (public for the UI snapshot tool). */
    void showPage (Page page);

private:
    void timerCallback() override { refreshFromProcessor(); }
    void setAdvancedVisible (bool visible);
    void updatePageVisibility();
    void layoutDynamicsPage (juce::Rectangle<int> area);
    void layoutSyllablePage (juce::Rectangle<int> area);
    void layoutDistancePage (juce::Rectangle<int> area);
    void layoutDeliveryPage (juce::Rectangle<int> area);
    void refreshHistoryControls();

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

    // Main row.
    ui::Knob inputGain, outputGain, threshold, amount, attack, release, mix, syllable, loudness, distance;
    // Dynamics page.
    ui::Knob ratio, knee, ceiling, articulation, sibilance, deEss, sibFreq, plosive, plosiveCut, plosiveFreq, memory, lift, hpf, breath;
    // Syllable page.
    ui::Knob syllableTarget, syllableMaxBoost, syllableMaxCut, syllableTolerance, syllableSpeed, syllableSensitivity, syllableContext;
    juce::Label syllableHint;
    // Distance page.
    ui::Knob distanceMaxGain, distanceResponse, distanceGuard, proximityRestore, room;
    juce::TextButton learnButton { "LEARN CLOSE" }, releaseButton { "AUTO REFERENCE" };
    juce::Label distanceStatus;
    int learnMessageTicks = 0;
    juce::String learnMessage;

    ui::Toggle bypass, autoGain;
    juce::TextButton advancedButton { "ADVANCED" };
    juce::TextButton pageDynamics { "DYNAMICS" }, pageSyllable { "SYLLABLE" }, pageDistance { "DISTANCE" }, pageDelivery { "DELIVERY" },
        pageTake { "TAKE" }, pageAssistant { "ASSISTANT" };
    [[nodiscard]] std::array<juce::TextButton*, kNumPages> pageButtons()
    {
        return { &pageDynamics, &pageSyllable, &pageDistance, &pageDelivery, &pageTake, &pageAssistant };
    }
    // Delivery page (v0.3): loudness target, true-peak ceiling, output loudness meter.
    juce::ComboBox loudnessTargetBox;
    juce::Label loudnessTargetLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> loudnessTargetAttachment;
    ui::Toggle truePeak;
    ui::Knob truePeakCeiling, noiseGuard;
    juce::TextButton loudnessResetButton { "RESET METER" };
    juce::Label deliveryReadout;
    juce::TextButton autoButton { "AUTO" }, recommendButton { "APPLY RECOMMENDED" };
    juce::Slider autoAmountSlider;
    juce::Label autoAmountLabel;
    juce::ComboBox characterBox;
    juce::Label characterLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> characterAttachment;
    ui::Knob drive;
    juce::ComboBox lookaheadBox;
    juce::Label lookaheadLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lookaheadAttachment;
    bool advancedVisible = true;
    Page page = Page::Dynamics;

    juce::Rectangle<int> headerArea;

    // v0.4: undo / redo, A/B compare, monitoring (difference, loudness-matched bypass), external key.
    juce::TextButton undoButton { "UNDO" }, redoButton { "REDO" }, slotAButton { "A" }, slotBButton { "B" }, copySlotButton { "A>B" };
    ui::Toggle delta, bypassMatch, externalKey;
    int historySeen = -1;

    // v0.5: the take on the host's timeline, the assistant.
    ui::TakePanel takePanel;
    ui::AssistantPanel assistantPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZygoteCompEditor)
};

} // namespace zygote

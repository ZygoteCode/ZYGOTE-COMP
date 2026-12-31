#include "PluginEditor/PluginEditor.h"

#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

namespace zygote
{
namespace
{
    using namespace params::id;
    namespace c = ui::colours;

    void setupComboLabel (juce::Label& label, const juce::String& text)
    {
        label.setText (text, juce::dontSendNotification);
        label.setJustificationType (juce::Justification::centred);
    }
} // namespace

ZygoteCompEditor::ZygoteCompEditor (ZygoteCompProcessor& p)
    : AudioProcessorEditor (p),
      processor (p),
      modeSelector (p.getValueTreeState(), mode,
                    [this] (int m) { params::applyModeDefaults (processor.getValueTreeState(), (dsp::AvdaMode) m); }),
      presetBar (p.getPresetManager(), p.getValueTreeState()),
      inputGain (p.getValueTreeState(), params::id::inputGain, "Input", c::metalLight, "Gain before processing (also drives the compressor)."),
      outputGain (p.getValueTreeState(), params::id::outputGain, "Output", c::metalLight, "Gain after processing and mix."),
      threshold (p.getValueTreeState(), params::id::threshold, "Threshold", c::leveler,
                 "Level where vocal leveling begins (power dB; a full-scale sine reads -3 dB)."),
      amount (p.getValueTreeState(), params::id::amount, "Amount", c::accent,
              "Depth of every dynamic action, the syllable and distance engines included. 0 % is fully transparent."),
      attack (p.getValueTreeState(), params::id::attack, "Attack", c::leveler, "Leveler attack time constant (63 % convention)."),
      release (p.getValueTreeState(), params::id::release, "Release", c::leveler,
               "Leveler fast release time constant; Phrase Memory adds a slower second stage after sustained compression."),
      mix (p.getValueTreeState(), params::id::mix, "Mix", c::metalLight, "Dry/wet balance (parallel processing)."),
      syllable (p.getValueTreeState(), params::id::syllable, "Syllable", c::syllable,
                "Syllable-synchronous gain: brings strong and weak syllables to a common level, one gain per syllable, "
                "without flattening each syllable's own shape. Works at zero latency; with LOOKAHEAD 20-40 ms the "
                "correction is in place before each syllable starts."),
      loudness (p.getValueTreeState(), params::id::loudness, "Loudness", c::loudness,
                "Smart loudness: brings the phrases to one loudness as the ear hears it, with a gain that moves only when that is "
                "worth more than being heard, and mostly where it is not heard. 0 % is off. Live it can only follow what it has "
                "heard so far; with READ TAKE (page TAKE) it is right from the first syllable."),
      distance (p.getValueTreeState(), params::id::distance, "Distance", c::distance,
                "Distance compensation: restores the level of a voice that moved away from the microphone, "
                "while deliberate changes of vocal effort (softer singing or speech) are largely left alone."),
      ratio (p.getValueTreeState(), params::id::ratio, "Ratio", c::leveler, "Leveler compression ratio."),
      knee (p.getValueTreeState(), params::id::knee, "Knee", c::leveler, "Width of the soft knee around the threshold."),
      ceiling (p.getValueTreeState(), params::id::peakCeiling, "Peak Ceiling", c::peak,
               "Peak control threshold, relative to the leveler threshold."),
      articulation (p.getValueTreeState(), params::id::articulation, "Articulation", c::articulation,
                    "Protects consonant onsets: lets them pass the peak stage and relieves the leveler on them."),
      sibilance (p.getValueTreeState(), params::id::sibilance, "Sibilance", c::sibilance,
                 "Keeps sibilants from driving the broadband compressor."),
      deEss (p.getValueTreeState(), params::id::deEss, "De-Ess", c::sibilance,
             "Maximum split-band cut, applied only to sibilance that is excessive for this voice."),
      sibFreq (p.getValueTreeState(), params::id::sibilanceFreq, "Sib Freq", c::sibilance, "Centre of the sibilance band."),
      plosive (p.getValueTreeState(), params::id::plosive, "Plosive", c::plosive,
               "Keeps microphone pops from driving the broadband compressor."),
      plosiveCut (p.getValueTreeState(), params::id::plosiveCut, "Pop Cut", c::plosive,
                  "Maximum low-shelf cut applied only while a pop is detected (no permanent low cut)."),
      plosiveFreq (p.getValueTreeState(), params::id::plosiveFreq, "Pop Freq", c::plosive, "Corner of the dynamic low-shelf cut."),
      memory (p.getValueTreeState(), params::id::phraseMemory, "Phrase Memory", c::leveler,
              "Slower release after sustained compression and gain freeze in pauses and breaths."),
      lift (p.getValueTreeState(), params::id::lift, "Lift", c::lift,
            "Maximum upward leveling for quiet phrases, limited by the noise floor."),
      hpf (p.getValueTreeState(), params::id::sidechainHpf, "SC HPF", c::metalLight, "High-pass filter of the leveler detector."),
      breath (p.getValueTreeState(), params::id::breath, "Breath", c::articulation,
              "Lowers audible breaths by up to this amount. Breaths are recognised relative to the voice: well below the "
              "vowels, above the room noise, without pitch, not a sibilant or a pop, longer than a consonant and shorter "
              "than a whispered passage. Works at zero latency; LOOKAHEAD 20-40 ms also catches the start of each breath."),
      syllableTarget (p.getValueTreeState(), params::id::syllableTarget, "Target", c::syllable,
                      "Where the syllables meet. Weak (0 %): strong syllables come down to the weak ones. Typical (50 %): "
                      "both move towards the typical level. Strong (100 %): weak syllables come up to the strong ones."),
      syllableMaxBoost (p.getValueTreeState(), params::id::syllableMaxBoost, "Max Boost", c::syllable,
                        "Largest boost given to a weak syllable. 0 dB = only cut strong syllables. Boosts are also limited "
                        "to keep syllables 20 dB above the noise floor."),
      syllableMaxCut (p.getValueTreeState(), params::id::syllableMaxCut, "Max Cut", c::syllable,
                      "Largest cut given to a strong syllable. 0 dB = only lift weak syllables."),
      syllableTolerance (p.getValueTreeState(), params::id::syllableTolerance, "Tolerance", c::syllable,
                         "Deviations smaller than this are left alone, so the natural contrast between stressed and "
                         "unstressed syllables survives. 0 dB levels every difference."),
      syllableSpeed (p.getValueTreeState(), params::id::syllableSpeed, "Speed", c::syllable,
                     "Time constant of the move to each syllable's gain. Shorter is tighter; longer is smoother."),
      syllableSensitivity (p.getValueTreeState(), params::id::syllableSensitivity, "Sensitivity", c::syllable,
                           "Dip between two syllables needed to treat them separately (dB). Lower values split "
                           "connected syllables more readily; higher values group them."),
      syllableContext (p.getValueTreeState(), params::id::syllableContext, "Context", c::syllable,
                       "How many recent syllables define the typical level. Short follows the phrase closely; long "
                       "keeps one reference over several phrases."),
      distanceMaxGain (p.getValueTreeState(), params::id::distanceMaxGain, "Max Gain", c::distance,
                       "Largest gain distance compensation may add. It is also limited so that only a voice at least "
                       "12 dB above the noise floor is lifted, and the lifted noise stays 25 dB below the close voice."),
      distanceResponse (p.getValueTreeState(), params::id::distanceResponse, "Response", c::distance,
                        "How quickly the compensation follows a change of distance (gain rises with this time constant "
                        "and falls four times faster)."),
      distanceGuard (p.getValueTreeState(), params::id::distanceGuard, "Effort Guard", c::distance,
                     "Protection of deliberate dynamics: a level drop that comes with the darker tone of a softer voice "
                     "is treated as effort, not distance, and compensated less. 0 % compensates every drop."),
      proximityRestore (p.getValueTreeState(), params::id::proximityRestore, "Proximity", c::distance,
                        "Restores the low end a directional microphone loses as the talker moves away (proximity "
                        "effect), in proportion to the distance gain. Use 0 % with omnidirectional microphones."),
      room (p.getValueTreeState(), params::id::room, "Room", c::distance,
            "Room reduction: lowers the late reverberation (the room tail) that makes a distant voice sound far away, "
            "using the reverberation time it estimates from the recording. Needs LOOKAHEAD 20 ms or more (it works "
            "inside the lookahead and adds no latency of its own). Strong settings can sound processed: listen."),
      bypass (p.getValueTreeState(), params::id::bypass, "BYPASS", "Click-free bypass (20 ms crossfade)."),
      autoGain (p.getValueTreeState(), params::id::autoGain, "AUTO GAIN",
                "Slow loudness-based make-up gain (K-weighted, gated, 10 s) for level-matched comparisons."),
      drive (p.getValueTreeState(), params::id::drive, "Drive", c::peak,
             "Amount of the selected colouration. At 0 % (or Character Off) the signal is untouched."),
      truePeak (p.getValueTreeState(), params::id::truePeak, "TRUE PEAK",
                "Oversampled true-peak limiter at the very end: no output sample and no inter-sample peak (as a "
                "BS.1770 meter reads it) exceeds the ceiling. Adds about 2 ms of latency, reported to the host."),
      truePeakCeiling (p.getValueTreeState(), params::id::truePeakCeiling, "Ceiling", c::peak,
                       "True-peak ceiling of the output (dBTP). -1 dBTP suits most podcast, streaming and broadcast specifications."),
      noiseGuard (p.getValueTreeState(), params::id::noiseGuard, "Noise Guard", c::loudness,
                  "With LOUDNESS on: where nobody speaks, takes back the gain that would lift the background, so that it stays as far "
                  "below the voice as it was, or 50 dB below it. 0 % leaves the gain where it is in the pauses."),
      delta (p.getValueTreeState(), params::id::delta, "DELTA",
             "Listen to the difference only: the processed signal minus the original (at matched loudness when MATCH "
             "is on), to hear exactly what the processing changes. Monitoring only: switch it off before rendering."),
      bypassMatch (p.getValueTreeState(), params::id::bypassMatch, "MATCH",
                   "Loudness-matched bypass: BYPASS plays the original at the loudness of the processed signal "
                   "(K-weighted, measured on the voice over 3 s), so the comparison is about sound, not level."),
      externalKey (p.getValueTreeState(), params::id::externalSidechain, "EXT KEY",
                   "External side-chain: the leveler and the peak control follow the plugin's side-chain input (route "
                   "a key signal to it in the host); the syllable, distance, breath, de-ess and plosive engines keep "
                   "following the voice. Without a side-chain signal the plugin keeps using its own input."),
      takePanel (p.getTakeController(), p.getValueTreeState()),
      assistantPanel (p.getAssistantController())
{
    setupComboLabel (characterLabel, "CHARACTER");
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.getValueTreeState().getParameter (params::id::character)))
        characterBox.addItemList (choice->choices, 1);
    characterBox.setTooltip ("Optional circuit-inspired colouration (not an emulation of any hardware). "
                             "FET-Inspired: even harmonic that grows with gain reduction. "
                             "Transformer-Inspired: saturation of low frequencies only.");
    characterBox.setTitle ("Character");
    characterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        p.getValueTreeState(), params::id::character, characterBox);

    setupComboLabel (lookaheadLabel, "LOOKAHEAD");
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.getValueTreeState().getParameter (params::id::lookahead)))
        lookaheadBox.addItemList (choice->choices, 1);
    lookaheadBox.setTooltip ("Optional lookahead. Off = zero latency. 20-40 ms lets the syllable gain and every gain "
                             "reduction be in place before the sound reaches the output; the latency is reported to "
                             "the host, which compensates it. Presets never change this setting.");
    lookaheadBox.setTitle ("Lookahead");
    lookaheadAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        p.getValueTreeState(), params::id::lookahead, lookaheadBox);

    syllableHint.setJustificationType (juce::Justification::centredLeft);
    syllableHint.setColour (juce::Label::textColourId, c::textSecondary);
    syllableHint.setMinimumHorizontalScale (0.7f);
    distanceStatus.setJustificationType (juce::Justification::centredLeft);
    distanceStatus.setColour (juce::Label::textColourId, c::textSecondary);
    distanceStatus.setMinimumHorizontalScale (0.7f);

    learnButton.setTooltip ("Press while the talker is at the normal, close position: the current level and tone "
                            "become the reference that distance compensation restores. Saved with the session.");
    learnButton.setTitle ("Learn close reference");
    learnButton.onClick = [this] { processor.requestDistanceLearn(); };
    releaseButton.setTooltip ("Forget the learned reference and track the close level automatically again.");
    releaseButton.setTitle ("Automatic reference");
    releaseButton.onClick = [this] {
        processor.requestDistanceRelease();
        learnMessage = "Reference: automatic";
        learnMessageTicks = 100;
    };

    setupComboLabel (loudnessTargetLabel, "LOUDNESS TARGET");
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.getValueTreeState().getParameter (params::id::loudnessTarget)))
        loudnessTargetBox.addItemList (choice->choices, 1);
    loudnessTargetBox.setTooltip ("Brings the output to an integrated loudness (ITU-R BS.1770 / EBU R128) with a slow, "
                                  "gated gain that holds in pauses: -23 LUFS broadcast, -19 LUFS mono podcast file, "
                                  "-16 LUFS podcast, -14 LUFS streaming. Use it with TRUE PEAK on.");
    loudnessTargetBox.setTitle ("Loudness target");
    loudnessTargetAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        p.getValueTreeState(), params::id::loudnessTarget, loudnessTargetBox);
    loudnessResetButton.setTooltip ("Restart the integrated loudness, loudness range and true-peak maximum.");
    loudnessResetButton.setTitle ("Reset loudness meter");
    loudnessResetButton.onClick = [this] { processor.requestLoudnessReset(); };
    deliveryReadout.setJustificationType (juce::Justification::centredLeft);
    deliveryReadout.setColour (juce::Label::textColourId, c::textSecondary);
    deliveryReadout.setMinimumHorizontalScale (0.7f);

    const auto tabs = pageButtons();
    for (int i = 0; i < kNumPages; ++i)
    {
        auto* b = tabs[(size_t) i];
        b->setClickingTogglesState (true);
        b->setRadioGroupId (0x5a17);
        b->setColour (juce::TextButton::buttonOnColourId, c::panelRaised.brighter (0.25f));
        b->setColour (juce::TextButton::textColourOnId, c::textPrimary);
        b->onClick = [this, b, i] { if (b->getToggleState()) showPage ((Page) i); };
    }
    pageDynamics.setTooltip ("Leveler, peak, articulation, sibilance, plosive, phrase memory, character.");
    pageSyllable.setTooltip ("Syllable-synchronous gain details.");
    pageDistance.setTooltip ("Distance compensation details, room reduction and the close reference.");
    pageDelivery.setTooltip ("Loudness target, true-peak ceiling, noise guard and the output loudness meter.");
    pageTake.setTooltip ("READ TAKE: play the take once, then the gains are right from the first syllable.");
    pageAssistant.setTooltip ("LISTEN: hears 15 s of the voice, tries some twenty settings on it and proposes up to three.");
    pageDynamics.setToggleState (true, juce::dontSendNotification);

    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &modeSelector, &presetBar, &inputMeter, &outputMeter, &grMeter, &dynamicsView, &engineStatus, &inputGain, &outputGain,
             &threshold, &amount, &attack, &release, &mix, &syllable, &distance, &ratio, &knee, &ceiling, &articulation,
             &sibilance, &deEss, &sibFreq, &plosive, &plosiveCut, &plosiveFreq, &memory, &lift, &hpf, &syllableTarget,
             &syllableMaxBoost, &syllableMaxCut, &syllableTolerance, &syllableSpeed, &syllableSensitivity, &syllableContext,
             &syllableHint, &distanceMaxGain, &distanceResponse, &distanceGuard, &proximityRestore, &learnButton,
             &releaseButton, &distanceStatus, &bypass, &autoGain, &advancedButton, &pageDynamics, &pageSyllable,
             &pageDistance, &autoButton, &recommendButton, &autoAmountSlider, &autoAmountLabel, &characterBox,
             &characterLabel, &drive, &lookaheadBox, &lookaheadLabel, &breath, &room, &pageDelivery, &loudnessTargetBox,
             &loudnessTargetLabel, &truePeak, &truePeakCeiling, &loudnessResetButton, &deliveryReadout, &undoButton,
             &redoButton, &slotAButton, &slotBButton, &copySlotButton, &delta, &bypassMatch, &externalKey, &loudness, &noiseGuard,
             &pageTake, &pageAssistant, &takePanel, &assistantPanel })
        addAndMakeVisible (comp);
    refreshHistoryControls();

    auto& autoCtl = p.getAutoController();
    autoButton.setClickingTogglesState (true);
    autoButton.setToggleState (autoCtl.isEnabled(), juce::dontSendNotification);
    autoButton.setColour (juce::TextButton::buttonOnColourId, ui::colours::lift);
    autoButton.setTooltip ("AUTO: analyses the voice (level, dynamic range, sibilance, pops, phrase variation, noise floor) "
                           "and adjusts threshold, ratio, de-ess, plosive protection, lift and sidechain HPF with hysteresis. "
                           "Any control you move yourself is left alone.");
    autoButton.setTitle ("Automatic adaptation");
    autoButton.onClick = [this] { processor.getAutoController().setEnabled (autoButton.getToggleState()); };
    recommendButton.setTooltip ("Apply the recommended settings now (also clears manual overrides of AUTO).");
    recommendButton.onClick = [this] {
        const EditHistory::ScopedAction edit (&processor.getEditHistory());
        processor.getAutoController().resetToRecommended();
    };

    // Undo / redo and A/B compare. A mode switch with its settings and a preset load are one step each.
    modeSelector.onEditBegin = [this] { processor.getEditHistory().beginAction(); };
    modeSelector.onEditEnd = [this] { processor.getEditHistory().endAction(); };
    presetBar.onEditBegin = [this] { processor.getEditHistory().beginAction(); };
    presetBar.onEditEnd = [this] { processor.getEditHistory().endAction(); };
    undoButton.setTooltip ("Undo the last edit (Ctrl+Z). A preset, a mode switch and an A/B switch are one step each; "
                           "host automation and the AUTO adaptation are not recorded.");
    redoButton.setTooltip ("Redo the edit just undone (Ctrl+Shift+Z or Ctrl+Y).");
    undoButton.setTitle ("Undo");
    redoButton.setTitle ("Redo");
    undoButton.onClick = [this] { processor.getEditHistory().undo(); refreshHistoryControls(); };
    redoButton.onClick = [this] { processor.getEditHistory().redo(); refreshHistoryControls(); };
    const juce::String slotTip ("A/B compare: A and B each keep a complete set of the sound controls; click to switch. "
                                "Lookahead, true peak, the external key and the monitoring switches are shared. "
                                "Both slots are saved with the session.");
    for (auto* b : { &slotAButton, &slotBButton })
    {
        b->setTooltip (slotTip);
        b->setColour (juce::TextButton::buttonOnColourId, c::accent.withAlpha (0.55f));
    }
    slotAButton.setTitle ("Compare slot A");
    slotBButton.setTitle ("Compare slot B");
    slotAButton.onClick = [this] { processor.getEditHistory().selectSlot (0); refreshHistoryControls(); };
    slotBButton.onClick = [this] { processor.getEditHistory().selectSlot (1); refreshHistoryControls(); };
    copySlotButton.setTitle ("Copy to the other slot");
    copySlotButton.onClick = [this] { processor.getEditHistory().copyToOtherSlot(); refreshHistoryControls(); };
    setWantsKeyboardFocus (true);

    setupComboLabel (autoAmountLabel, "AUTO AMOUNT");
    autoAmountSlider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    autoAmountSlider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    autoAmountSlider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    autoAmountSlider.setRange (0.0, 100.0, 1.0);
    autoAmountSlider.setTextValueSuffix (" %");
    autoAmountSlider.setValue (autoCtl.getAmount() * 100.0, juce::dontSendNotification);
    autoAmountSlider.setDoubleClickReturnValue (true, 100.0);
    autoAmountSlider.setColour (juce::Slider::rotarySliderFillColourId, ui::colours::lift);
    autoAmountSlider.setTooltip ("How far AUTO moves from the mode's suggested values towards its recommendation.");
    autoAmountSlider.setTitle ("Auto amount");
    autoAmountSlider.onValueChange = [this] { processor.getAutoController().setAmount ((float) autoAmountSlider.getValue() / 100.0f); };

    // After the children exist, so that every child (e.g. slider text boxes) is rebuilt with it.
    setLookAndFeel (&lookAndFeel);

    advancedButton.setClickingTogglesState (true);
    advancedButton.setToggleState (true, juce::dontSendNotification);
    advancedButton.setTooltip ("Show or hide the advanced controls.");
    advancedButton.onClick = [this] { setAdvancedVisible (advancedButton.getToggleState()); };

    updatePageVisibility();
    setResizable (true, true);
    setResizeLimits (960, 640, 1920, 1280);
    setSize (1120, 740);
    startTimerHz (50);
}

ZygoteCompEditor::~ZygoteCompEditor()
{
    stopTimer();
    processor.getEditHistory().commitOpenActions(); // an edit left open by a drag in progress
    setLookAndFeel (nullptr);
}

bool ZygoteCompEditor::keyPressed (const juce::KeyPress& key)
{
    using juce::KeyPress;
    using juce::ModifierKeys;
    if (key == KeyPress ('z', ModifierKeys::commandModifier, 0))
    {
        processor.getEditHistory().undo();
        refreshHistoryControls();
        return true;
    }
    if (key == KeyPress ('z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0)
        || key == KeyPress ('y', ModifierKeys::commandModifier, 0))
    {
        processor.getEditHistory().redo();
        refreshHistoryControls();
        return true;
    }
    return false;
}

void ZygoteCompEditor::refreshHistoryControls()
{
    auto& history = processor.getEditHistory();
    historySeen = history.getChangeCount();
    undoButton.setEnabled (history.canUndo());
    redoButton.setEnabled (history.canRedo());
    const int slot = history.getActiveSlot();
    slotAButton.setToggleState (slot == 0, juce::dontSendNotification);
    slotBButton.setToggleState (slot == 1, juce::dontSendNotification);
    copySlotButton.setButtonText (slot == 0 ? "A>B" : "B>A");
    copySlotButton.setTooltip (slot == 0 ? "Copy the current settings (A) to slot B." : "Copy the current settings (B) to slot A.");
}

void ZygoteCompEditor::showPage (Page newPage)
{
    page = newPage;
    const auto tabs = pageButtons();
    for (int i = 0; i < kNumPages; ++i)
        tabs[(size_t) i]->setToggleState (page == (Page) i, juce::dontSendNotification);
    updatePageVisibility();
    resized();
}

void ZygoteCompEditor::setAdvancedVisible (bool visible)
{
    advancedVisible = visible;
    updatePageVisibility();
    resized();
}

void ZygoteCompEditor::updatePageVisibility()
{
    const bool dyn = advancedVisible && page == Page::Dynamics;
    const bool syl = advancedVisible && page == Page::Syllable;
    const bool dis = advancedVisible && page == Page::Distance;
    const bool del = advancedVisible && page == Page::Delivery;
    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &ratio, &knee, &ceiling, &articulation, &sibilance, &deEss, &sibFreq, &plosive, &plosiveCut, &plosiveFreq,
             &memory, &lift, &hpf, &breath, &autoAmountSlider, &autoAmountLabel, &characterBox, &characterLabel, &drive })
        comp->setVisible (dyn);
    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &loudnessTargetBox, &loudnessTargetLabel, &truePeak, &truePeakCeiling, &noiseGuard, &loudnessResetButton, &deliveryReadout })
        comp->setVisible (del);
    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &syllableTarget, &syllableMaxBoost, &syllableMaxCut, &syllableTolerance, &syllableSpeed, &syllableSensitivity,
             &syllableContext, &syllableHint })
        comp->setVisible (syl);
    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &distanceMaxGain, &distanceResponse, &distanceGuard, &proximityRestore, &room, &learnButton, &releaseButton,
             &distanceStatus })
        comp->setVisible (dis);
    takePanel.setVisible (advancedVisible && page == Page::Take);
    assistantPanel.setVisible (advancedVisible && page == Page::Assistant);
    for (auto* b : pageButtons())
        b->setVisible (advancedVisible);
}

void ZygoteCompEditor::paint (juce::Graphics& g)
{
    g.fillAll (c::background);
    juce::ColourGradient vignette (juce::Colour (0xff1b1e23), (float) getWidth() * 0.5f, 0.0f,
                                   c::background, (float) getWidth() * 0.5f, (float) getHeight(), false);
    g.setGradientFill (vignette);
    g.fillRect (getLocalBounds());

    auto h = headerArea.toFloat();
    // The title shrinks to fit the space the preset browser leaves; the subtitle shows when it fits.
    const float titleRoom = (float) presetBar.getX() - 30.0f;
    float titleSize = h.getHeight() * 0.46f;
    float titleW = juce::GlyphArrangement::getStringWidth (ui::displayFont (titleSize), "ZYGOTE COMP");
    if (titleW > titleRoom && titleW > 0.0f)
    {
        titleSize *= juce::jmax (0.6f, titleRoom / titleW);
        titleW = juce::GlyphArrangement::getStringWidth (ui::displayFont (titleSize), "ZYGOTE COMP");
    }
    g.setColour (c::textPrimary);
    g.setFont (ui::displayFont (titleSize));
    g.drawText ("ZYGOTE COMP", h.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
    const juce::String subtitle (juce::CharPointer_UTF8 ("ADAPTIVE VOCAL DYNAMICS  \xc2\xb7  AVDA"));
    const auto subtitleFont = ui::font (h.getHeight() * 0.22f, true);
    if (30.0f + titleW + juce::GlyphArrangement::getStringWidth (subtitleFont, subtitle) + 12.0f <= (float) presetBar.getX())
    {
        g.setColour (c::textMuted);
        g.setFont (subtitleFont);
        g.drawText (subtitle, h.withTrimmedLeft (30.0f + titleW), juce::Justification::centredLeft);
    }
    g.setColour (c::panelEdge);
    g.drawHorizontalLine (headerArea.getBottom(), 0.0f, (float) getWidth());
}

void ZygoteCompEditor::layoutDynamicsPage (juce::Rectangle<int> adv)
{
    // nullptr slots: 0 = auto amount, 1 = character selector.
    juce::Component* cells[] = { &ratio, &knee, &ceiling, &articulation, &sibilance, &deEss, &sibFreq,
                                 &plosive, &plosiveCut, &plosiveFreq, &memory, &lift, &breath, &hpf, nullptr, nullptr, &drive };
    const int n = (int) std::size (cells);
    const int w = adv.getWidth() / n;
    int special = 0;
    for (int i = 0; i < n; ++i)
    {
        const juce::Rectangle<int> cell (adv.getX() + i * w, adv.getY(), w, adv.getHeight());
        if (cells[i] != nullptr)
        {
            cells[i]->setBounds (cell);
            continue;
        }
        auto c2 = cell;
        const int labelH = juce::jlimit (14, 20, c2.getHeight() / 7);
        if (special++ == 0)
        {
            autoAmountLabel.setBounds (c2.removeFromTop (labelH));
            autoAmountSlider.setBounds (c2);
        }
        else
        {
            characterLabel.setBounds (c2.removeFromTop (labelH));
            characterBox.setBounds (c2.withSizeKeepingCentre (c2.getWidth() - 4, juce::jmin (26, c2.getHeight())));
        }
    }
}

void ZygoteCompEditor::layoutSyllablePage (juce::Rectangle<int> adv)
{
    juce::Component* cells[] = { &syllableTarget, &syllableMaxBoost, &syllableMaxCut, &syllableTolerance,
                                 &syllableSpeed, &syllableSensitivity, &syllableContext };
    const int w = adv.getWidth() / 12; // same cell width as a 12-cell page; the hint takes the rest
    for (auto* cell : cells)
        cell->setBounds (adv.removeFromLeft (w));
    syllableHint.setBounds (adv.reduced (12, 8));
}

void ZygoteCompEditor::layoutDistancePage (juce::Rectangle<int> adv)
{
    const int w = adv.getWidth() / 12;
    for (juce::Component* cell : std::initializer_list<juce::Component*> { &distanceMaxGain, &distanceResponse, &distanceGuard,
                                                                           &proximityRestore, &room })
        cell->setBounds (adv.removeFromLeft (w));
    auto buttons = adv.removeFromLeft (w * 2).reduced (10, 0);
    const int bh = juce::jmin (30, buttons.getHeight() / 3);
    buttons = buttons.withSizeKeepingCentre (buttons.getWidth(), bh * 2 + 10);
    learnButton.setBounds (buttons.removeFromTop (bh));
    buttons.removeFromTop (10);
    releaseButton.setBounds (buttons.removeFromTop (bh));
    distanceStatus.setBounds (adv.reduced (12, 8));
}

void ZygoteCompEditor::layoutDeliveryPage (juce::Rectangle<int> adv)
{
    const int w = adv.getWidth() / 12;
    auto target = adv.removeFromLeft (w * 2).reduced (8, 0);
    const int labelH = juce::jlimit (14, 20, target.getHeight() / 7);
    loudnessTargetLabel.setBounds (target.removeFromTop (labelH));
    loudnessTargetBox.setBounds (target.withSizeKeepingCentre (target.getWidth(), juce::jmin (28, target.getHeight())));
    auto tp = adv.removeFromLeft (w * 2).reduced (12, 0);
    truePeak.setBounds (tp.withSizeKeepingCentre (tp.getWidth(), juce::jmin (30, tp.getHeight())));
    truePeakCeiling.setBounds (adv.removeFromLeft (w));
    noiseGuard.setBounds (adv.removeFromLeft (w));
    auto reset = adv.removeFromLeft (w * 2).reduced (10, 0);
    loudnessResetButton.setBounds (reset.withSizeKeepingCentre (reset.getWidth(), juce::jmin (30, reset.getHeight())));
    deliveryReadout.setBounds (adv.reduced (12, 8));
}

void ZygoteCompEditor::resized()
{
    auto r = getLocalBounds();
    const float sy = (float) getHeight() / 740.0f;
    auto px = [sy] (float v) { return juce::roundToInt (v * sy); };

    headerArea = r.removeFromTop (px (56.0f));
    {
        auto h = headerArea.reduced (px (14.0f), px (12.0f));
        // Monitoring: bypass, matched bypass, difference.
        bypass.setBounds (h.removeFromRight (px (100.0f)));
        h.removeFromRight (px (4.0f));
        bypassMatch.setBounds (h.removeFromRight (px (80.0f)));
        h.removeFromRight (px (4.0f));
        delta.setBounds (h.removeFromRight (px (80.0f)));
        h.removeFromRight (px (14.0f));
        // A/B compare, undo / redo, preset browser.
        copySlotButton.setBounds (h.removeFromRight (px (46.0f)));
        h.removeFromRight (px (3.0f));
        slotBButton.setBounds (h.removeFromRight (px (28.0f)));
        h.removeFromRight (px (3.0f));
        slotAButton.setBounds (h.removeFromRight (px (28.0f)));
        h.removeFromRight (px (10.0f));
        redoButton.setBounds (h.removeFromRight (px (52.0f)));
        h.removeFromRight (px (3.0f));
        undoButton.setBounds (h.removeFromRight (px (52.0f)));
        h.removeFromRight (px (12.0f));
        presetBar.setBounds (h.removeFromRight (juce::jmin (px (470.0f), h.getWidth() - px (190.0f))).reduced (0, px (1.0f)));
    }

    r.reduce (px (14.0f), px (10.0f));
    {
        auto row = r.removeFromTop (px (34.0f));
        recommendButton.setBounds (row.removeFromRight (px (170.0f)));
        row.removeFromRight (px (6.0f));
        autoButton.setBounds (row.removeFromRight (px (78.0f)));
        row.removeFromRight (px (6.0f));
        autoGain.setBounds (row.removeFromRight (px (124.0f)));
        row.removeFromRight (px (14.0f));
        modeSelector.setBounds (row);
    }
    r.removeFromTop (px (10.0f));

    // Advanced section at the bottom: page tabs, the collapse toggle and the lookahead.
    {
        auto bar = r.removeFromBottom (px (26.0f));
        auto look = bar.removeFromRight (px (210.0f));
        lookaheadLabel.setBounds (look.removeFromLeft (px (96.0f)));
        lookaheadBox.setBounds (look.reduced (0, px (1.0f)));
        bar.removeFromRight (px (10.0f));
        externalKey.setBounds (bar.removeFromRight (px (104.0f)));
        const int tabW = juce::jmin (px (100.0f), (bar.getWidth() - px (120.0f)) / kNumPages - px (4.0f));
        for (auto* b : pageButtons())
        {
            b->setBounds (bar.removeFromLeft (tabW));
            bar.removeFromLeft (px (4.0f));
        }
        advancedButton.setBounds (bar.withSizeKeepingCentre (juce::jmin (px (130.0f), bar.getWidth() - px (8.0f)), bar.getHeight()));
    }
    if (advancedVisible)
    {
        r.removeFromBottom (px (4.0f));
        auto adv = r.removeFromBottom (px (112.0f));
        r.removeFromBottom (px (6.0f));
        switch (page)
        {
            case Page::Dynamics: layoutDynamicsPage (adv); break;
            case Page::Syllable: layoutSyllablePage (adv); break;
            case Page::Distance: layoutDistancePage (adv); break;
            case Page::Delivery: layoutDeliveryPage (adv); break;
            case Page::Take: takePanel.setBounds (adv); break;
            case Page::Assistant: assistantPanel.setBounds (adv); break;
        }
    }
    r.removeFromBottom (px (6.0f));

    // Left: input meter + input gain. Right: output + GR meters + output gain.
    auto left = r.removeFromLeft (px (86.0f));
    inputGain.setBounds (left.removeFromBottom (px (96.0f)));
    inputMeter.setBounds (left.reduced (0, px (2.0f)));
    r.removeFromLeft (px (10.0f));

    auto right = r.removeFromRight (px (150.0f));
    outputGain.setBounds (right.removeFromBottom (px (96.0f)).withTrimmedLeft (px (40.0f)));
    grMeter.setBounds (right.removeFromLeft (px (62.0f)).reduced (0, px (2.0f)));
    outputMeter.setBounds (right.reduced (0, px (2.0f)));
    r.removeFromRight (px (10.0f));

    // Centre: dynamics view, engine status, main knobs.
    auto knobs = r.removeFromBottom (px (124.0f));
    r.removeFromBottom (px (8.0f));
    engineStatus.setBounds (r.removeFromBottom (px (30.0f)));
    r.removeFromBottom (px (8.0f));
    dynamicsView.setBounds (r);

    const int bigW = juce::jmin (knobs.getWidth() / 5, px (140.0f));
    const int smallW = (knobs.getWidth() - bigW) / 7;
    threshold.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    attack.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    release.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    amount.setBounds (knobs.removeFromLeft (bigW));
    syllable.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    loudness.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    distance.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    mix.setBounds (knobs.reduced (0, px (8.0f)));
}

void ZygoteCompEditor::refreshFromProcessor()
{
    auto& m = const_cast<MeterState&> (processor.getMeters());
    constexpr float dt = 1.0f / 50.0f;
    const int ch = m.numChannels.load (std::memory_order_relaxed);
    auto& vts = processor.getValueTreeState();

    if (processor.getEditHistory().getChangeCount() != historySeen)
        refreshHistoryControls();
    {
        // The external key is asked for but the host feeds no side-chain: say so on the switch.
        const bool keyOn = vts.getRawParameterValue (params::id::externalSidechain)->load() >= 0.5f;
        const bool missing = keyOn && ! m.sidechainConnected.load (std::memory_order_relaxed);
        const juce::String keyText (missing ? "KEY: NONE" : "EXT KEY");
        if (externalKey.button.getButtonText() != keyText)
            externalKey.button.setButtonText (keyText);
    }

    const float inL = MeterState::take (m.inputPeak[0]), inR = MeterState::take (m.inputPeak[1]);
    const float outL = MeterState::take (m.outputPeak[0]), outR = MeterState::take (m.outputPeak[1]);
    inputMeter.push (inL, inR, ch, dt);
    outputMeter.push (outL, outR, ch, dt);

    const float amountNow = vts.getRawParameterValue (params::id::amount)->load();
    const float grLev = MeterState::take (m.grLeveler) * amountNow;
    const float grPk = MeterState::take (m.grPeak) * amountNow;
    const float grBb = MeterState::take (m.grBroadband) * amountNow;
    const float grSib = MeterState::take (m.grSibilance);
    const float grPlo = MeterState::take (m.grPlosive);
    const float liftDb = MeterState::take (m.lift) * amountNow;
    const float sylBoost = MeterState::take (m.syllableBoost) * amountNow;
    const float sylCut = MeterState::take (m.syllableCut) * amountNow;
    const float distGain = m.distanceGainDb.load (std::memory_order_relaxed) * amountNow;
    const bool loudnessOn = vts.getRawParameterValue (params::id::loudness)->load() * amountNow > 0.0f;
    const float deliveryGain = m.targetGainDb.load (std::memory_order_relaxed);
    const bool takeInUse = m.takeInUse.load (std::memory_order_relaxed);
    grMeter.push (grBb, 0.0f, 1, dt);

    ui::DynamicsView::Frame f;
    f.inDb = ui::gainToDb (juce::jmax (inL, inR));
    f.outDb = ui::gainToDb (juce::jmax (outL, outR));
    f.grLeveler = juce::jmax (0.0f, grLev);
    f.grPeak = juce::jmax (0.0f, grPk);
    f.grSibilance = grSib;
    f.grPlosive = grPlo;
    f.lift = liftDb;
    f.syllableBoost = sylBoost;
    f.syllableCut = sylCut;
    f.distanceGain = distGain;
    f.phraseGain = m.phraseGainDb.load (std::memory_order_relaxed);
    f.loudnessOn = loudnessOn;
    dynamicsView.push (f);
    dynamicsView.repaint();

    const bool syllableOn = vts.getRawParameterValue (params::id::syllable)->load() > 0.0f;
    const bool distanceOn = vts.getRawParameterValue (params::id::distance)->load() > 0.0f;
    const bool pinned = m.distancePinned.load (std::memory_order_relaxed);
    const bool nucleus = m.nucleusSeen.exchange (false, std::memory_order_relaxed);
    ui::EngineStatus::State s;
    s.voiceActive = m.activeSeen.exchange (false, std::memory_order_relaxed);
    s.articulation = MeterState::take (m.confArticulation);
    s.sibilance = MeterState::take (m.confSibilance);
    s.plosive = MeterState::take (m.confPlosive);
    s.syllable = (syllableOn && nucleus) ? 1.0f : 0.0f;
    s.distance = distanceOn ? juce::jlimit (0.0f, 1.0f, distGain / 6.0f) : 0.0f;
    s.phraseLevelDb = m.phraseLevelDb.load (std::memory_order_relaxed);
    s.floorDb = m.floorDb.load (std::memory_order_relaxed);
    s.autoGainDb = m.autoGainDb.load (std::memory_order_relaxed);
    s.autoGainOn = vts.getRawParameterValue (params::id::autoGain)->load() >= 0.5f;
    s.distanceOn = distanceOn;
    s.distanceGainDb = distGain;
    s.distancePinned = pinned;
    s.takeInUse = takeInUse;
    s.latencySamples = processor.getReportedLatency();
    s.sampleRate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    auto& autoCtl = processor.getAutoController();
    s.autoText = autoCtl.getStatusText();
    if (autoButton.getToggleState() != autoCtl.isEnabled())
        autoButton.setToggleState (autoCtl.isEnabled(), juce::dontSendNotification);
    engineStatus.setState (s);

    // Learn feedback.
    if (const int result = processor.takeDistanceLearnResult(); result != 0)
    {
        learnMessage = result > 0 ? "Close reference learned" : "Learn needs half a second of voice first";
        learnMessageTicks = 150;
    }
    if (learnMessageTicks > 0)
        --learnMessageTicks;

    if (++refreshCounter % 5 == 0)
    {
        if (takePanel.isVisible())
            takePanel.update (takeInUse);
        if (assistantPanel.isVisible())
            assistantPanel.update();
    }
    if (refreshCounter % 10 == 0)
    {
        presetBar.update();

        // Page read-outs at 5 Hz.
        const bool lookaheadOff = vts.getRawParameterValue (params::id::lookahead)->load() < 0.5f;
        const float sylNow = m.syllableGainDb.load() * amountNow;
        const juce::String sylText = std::abs (sylNow) < 0.05f ? juce::String ("0.0")
                                                                : (sylNow > 0.0f ? "+" : "") + juce::String (sylNow, 1);
        juce::String hint = syllableOn ? "Syllable gain now " + sylText + " dB."
                                       : juce::String ("Turn up SYLLABLE (main row) to level syllables.");
        hint << "  Gain moves once per syllable and holds over its nucleus.";
        if (lookaheadOff)
            hint << "  Zero latency: weak syllables are lifted from about 30 ms into the syllable; "
                    "LOOKAHEAD 20-40 ms puts the change before the syllable.";
        syllableHint.setText (hint, juce::dontSendNotification);

        juce::String status = learnMessageTicks > 0 ? learnMessage + ".  " : juce::String();
        status << "Reference: " << (pinned ? "learned" : "automatic") << ".  ";
        if (distanceOn)
            status << "Gain +" << juce::String (distGain, 1) << " dB, deficit " << juce::String (m.distanceDeficitDb.load(), 1)
                   << " dB, effort evidence " << juce::roundToInt (m.distanceEffort.load() * 100.0f) << " %.";
        else
            status << "Turn up DISTANCE (main row) to compensate.";
        const float roomNow = vts.getRawParameterValue (params::id::room)->load();
        if (! m.roomAvailable.load())
            status << "  Room reduction needs LOOKAHEAD 20 ms or more.";
        else if (roomNow > 0.0f)
            status << "  Room: T60 " << juce::String (m.roomT60.load(), 2) << " s, tail reduced by about "
                   << juce::String (m.roomSuppressionDb.load(), 1) << " dB.";
        distanceStatus.setText (status, juce::dontSendNotification);

        auto lufs = [] (float v, const char* unit) {
            return std::isfinite (v) ? juce::String (v, 1) + " " + unit : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"));
        };
        juce::String d;
        d << "M " << lufs (m.momentaryLufs.load(), "LUFS") << "   S " << lufs (m.shortTermLufs.load(), "LUFS") << "   I "
          << lufs (m.integratedLufs.load(), "LUFS") << "   LRA " << lufs (m.loudnessRangeLu.load(), "LU") << "   TP max "
          << lufs (m.truePeakMaxDbtp.load(), "dBTP");
        auto signedDb = [] (float v) { return juce::String (v >= 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; };
        if (loudnessOn)
        {
            d << "   Loudness gain " << signedDb (deliveryGain) << (takeInUse ? " (take)" : " (this phrase " + signedDb (m.phraseGainDb.load()) + ")");
            if (const float guard = MeterState::take (m.noiseGuardDb); guard > 0.05f)
                d << "   Guard -" << juce::String (guard, 1) << " dB";
        }
        else if (vts.getRawParameterValue (params::id::loudnessTarget)->load() >= 0.5f)
            d << "   Target gain " << signedDb (deliveryGain) << (takeInUse ? " (take)" : "");
        const float tpGr = MeterState::take (m.grTruePeak);
        if (m.truePeakActive.load())
            d << "   Limiting " << juce::String (tpGr, 1) << " dB";
        deliveryReadout.setText (d, juce::dontSendNotification);
        releaseButton.setEnabled (pinned);
    }
}

} // namespace zygote

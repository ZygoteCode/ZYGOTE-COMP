#include "PluginEditor/PluginEditor.h"

#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

namespace zygote
{
namespace
{
    using namespace params::id;
    namespace c = ui::colours;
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
              "Depth of every dynamic action. 0 % is fully transparent."),
      attack (p.getValueTreeState(), params::id::attack, "Attack", c::leveler, "Leveler attack time constant (63 % convention)."),
      release (p.getValueTreeState(), params::id::release, "Release", c::leveler,
               "Leveler fast release time constant; Phrase Memory adds a slower second stage after sustained compression."),
      mix (p.getValueTreeState(), params::id::mix, "Mix", c::metalLight, "Dry/wet balance (parallel processing)."),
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
      bypass (p.getValueTreeState(), params::id::bypass, "BYPASS", "Click-free bypass (20 ms crossfade)."),
      autoGain (p.getValueTreeState(), params::id::autoGain, "AUTO GAIN",
                "Slow loudness-based make-up gain (K-weighted, gated, 10 s) for level-matched comparisons."),
      drive (p.getValueTreeState(), params::id::drive, "Drive", c::peak,
             "Amount of the selected colouration. At 0 % (or Character Off) the signal is untouched.")
{
    characterLabel.setText ("CHARACTER", juce::dontSendNotification);
    characterLabel.setJustificationType (juce::Justification::centred);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p.getValueTreeState().getParameter (params::id::character)))
        characterBox.addItemList (choice->choices, 1);
    characterBox.setTooltip ("Optional circuit-inspired colouration (not an emulation of any hardware). "
                             "FET-Inspired: even harmonic that grows with gain reduction. "
                             "Transformer-Inspired: saturation of low frequencies only.");
    characterBox.setTitle ("Character");
    characterAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
        p.getValueTreeState(), params::id::character, characterBox);
    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &modeSelector, &presetBar, &inputMeter, &outputMeter, &grMeter, &dynamicsView, &engineStatus, &inputGain, &outputGain,
             &threshold, &amount, &attack, &release, &mix, &ratio, &knee, &ceiling, &articulation, &sibilance, &deEss,
             &sibFreq, &plosive, &plosiveCut, &plosiveFreq, &memory, &lift, &hpf, &bypass, &autoGain, &advancedButton,
             &autoButton, &recommendButton, &autoAmountSlider, &autoAmountLabel, &characterBox, &characterLabel, &drive })
        addAndMakeVisible (comp);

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
    recommendButton.onClick = [this] { processor.getAutoController().resetToRecommended(); };

    autoAmountLabel.setText ("AUTO AMOUNT", juce::dontSendNotification);
    autoAmountLabel.setJustificationType (juce::Justification::centred);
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

    setResizable (true, true);
    setResizeLimits (900, 600, 1920, 1280);
    setSize (1080, 720);
    startTimerHz (50);
}

ZygoteCompEditor::~ZygoteCompEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ZygoteCompEditor::setAdvancedVisible (bool visible)
{
    advancedVisible = visible;
    for (juce::Component* comp : std::initializer_list<juce::Component*> {
             &ratio, &knee, &ceiling, &articulation, &sibilance, &deEss, &sibFreq, &plosive, &plosiveCut, &plosiveFreq,
             &memory, &lift, &hpf, &autoAmountSlider, &autoAmountLabel, &characterBox, &characterLabel, &drive })
        comp->setVisible (visible);
    resized();
}

void ZygoteCompEditor::paint (juce::Graphics& g)
{
    g.fillAll (c::background);
    juce::ColourGradient vignette (juce::Colour (0xff1b1e23), (float) getWidth() * 0.5f, 0.0f,
                                   c::background, (float) getWidth() * 0.5f, (float) getHeight(), false);
    g.setGradientFill (vignette);
    g.fillRect (getLocalBounds());

    auto h = headerArea.toFloat();
    g.setColour (c::textPrimary);
    g.setFont (ui::displayFont (h.getHeight() * 0.46f));
    g.drawText ("ZYGOTE COMP", h.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
    const float titleW = juce::GlyphArrangement::getStringWidth (ui::displayFont (h.getHeight() * 0.46f), "ZYGOTE COMP");
    g.setColour (c::textMuted);
    g.setFont (ui::font (h.getHeight() * 0.22f, true));
    g.drawText (juce::String (juce::CharPointer_UTF8 ("ADAPTIVE VOCAL DYNAMICS  \xc2\xb7  AVDA")),
                h.withTrimmedLeft (30.0f + titleW), juce::Justification::centredLeft);
    g.setColour (c::panelEdge);
    g.drawHorizontalLine (headerArea.getBottom(), 0.0f, (float) getWidth());
}

void ZygoteCompEditor::resized()
{
    auto r = getLocalBounds();
    const float sy = (float) getHeight() / 720.0f;
    auto px = [sy] (float v) { return juce::roundToInt (v * sy); };

    headerArea = r.removeFromTop (px (56.0f));
    {
        auto h = headerArea.reduced (px (14.0f), px (12.0f));
        bypass.setBounds (h.removeFromRight (px (110.0f)));
        h.removeFromRight (px (12.0f));
        autoGain.setBounds (h.removeFromRight (px (130.0f)));
        h.removeFromRight (px (16.0f));
        presetBar.setBounds (h.removeFromRight (juce::jmin (px (470.0f), h.getWidth() - px (380.0f))).reduced (0, px (1.0f)));
    }

    r.reduce (px (14.0f), px (10.0f));
    {
        auto row = r.removeFromTop (px (34.0f));
        recommendButton.setBounds (row.removeFromRight (px (170.0f)));
        row.removeFromRight (px (6.0f));
        autoButton.setBounds (row.removeFromRight (px (78.0f)));
        row.removeFromRight (px (14.0f));
        modeSelector.setBounds (row);
    }
    r.removeFromTop (px (10.0f));

    // Advanced row at the bottom.
    auto advToggle = r.removeFromBottom (px (24.0f));
    advancedButton.setBounds (advToggle.withSizeKeepingCentre (px (130.0f), advToggle.getHeight()));
    if (advancedVisible)
    {
        auto adv = r.removeFromBottom (px (112.0f));
        r.removeFromBottom (px (6.0f));
        // nullptr slots: 0 = auto amount, 1 = character selector.
        juce::Component* advKnobs[] = { &ratio, &knee, &ceiling, &articulation, &sibilance, &deEss, &sibFreq,
                                        &plosive, &plosiveCut, &plosiveFreq, &memory, &lift, &hpf, nullptr, nullptr, &drive };
        const int n = (int) std::size (advKnobs);
        const int w = adv.getWidth() / n;
        int special = 0;
        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<int> cell (adv.getX() + i * w, adv.getY(), w, adv.getHeight());
            if (advKnobs[i] != nullptr)
            {
                advKnobs[i]->setBounds (cell);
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
                characterBox.setBounds (c2.withSizeKeepingCentre (c2.getWidth() - 4, px (26.0f)));
            }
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
    auto knobs = r.removeFromBottom (px (128.0f));
    r.removeFromBottom (px (8.0f));
    engineStatus.setBounds (r.removeFromBottom (px (30.0f)));
    r.removeFromBottom (px (8.0f));
    dynamicsView.setBounds (r);

    const int bigW = juce::jmin (knobs.getWidth() / 4, px (150.0f));
    const int smallW = (knobs.getWidth() - bigW) / 4;
    threshold.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    attack.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    amount.setBounds (knobs.removeFromLeft (bigW));
    release.setBounds (knobs.removeFromLeft (smallW).reduced (0, px (8.0f)));
    mix.setBounds (knobs.reduced (0, px (8.0f)));
}

void ZygoteCompEditor::refreshFromProcessor()
{
    auto& m = const_cast<MeterState&> (processor.getMeters());
    constexpr float dt = 1.0f / 50.0f;
    const int ch = m.numChannels.load (std::memory_order_relaxed);

    const float inL = MeterState::take (m.inputPeak[0]), inR = MeterState::take (m.inputPeak[1]);
    const float outL = MeterState::take (m.outputPeak[0]), outR = MeterState::take (m.outputPeak[1]);
    inputMeter.push (inL, inR, ch, dt);
    outputMeter.push (outL, outR, ch, dt);

    const float amountNow = processor.getValueTreeState().getRawParameterValue (params::id::amount)->load();
    const float grLev = MeterState::take (m.grLeveler) * amountNow;
    const float grPk = MeterState::take (m.grPeak) * amountNow;
    const float grBb = MeterState::take (m.grBroadband) * amountNow;
    const float grSib = MeterState::take (m.grSibilance);
    const float grPlo = MeterState::take (m.grPlosive);
    const float liftDb = MeterState::take (m.lift) * amountNow;
    grMeter.push (grBb, 0.0f, 1, dt);

    ui::DynamicsView::Frame f;
    f.inDb = ui::gainToDb (juce::jmax (inL, inR));
    f.outDb = ui::gainToDb (juce::jmax (outL, outR));
    f.grLeveler = juce::jmax (0.0f, grLev);
    f.grPeak = juce::jmax (0.0f, grPk);
    f.grSibilance = grSib;
    f.grPlosive = grPlo;
    f.lift = liftDb;
    dynamicsView.push (f);
    dynamicsView.repaint();

    ui::EngineStatus::State s;
    s.voiceActive = m.activeSeen.exchange (false, std::memory_order_relaxed);
    s.articulation = MeterState::take (m.confArticulation);
    s.sibilance = MeterState::take (m.confSibilance);
    s.plosive = MeterState::take (m.confPlosive);
    s.phraseLevelDb = m.phraseLevelDb.load (std::memory_order_relaxed);
    s.floorDb = m.floorDb.load (std::memory_order_relaxed);
    s.autoGainDb = m.autoGainDb.load (std::memory_order_relaxed);
    s.autoGainOn = processor.getValueTreeState().getRawParameterValue (params::id::autoGain)->load() >= 0.5f;
    auto& autoCtl = processor.getAutoController();
    s.autoText = autoCtl.getStatusText();
    if (autoButton.getToggleState() != autoCtl.isEnabled())
        autoButton.setToggleState (autoCtl.isEnabled(), juce::dontSendNotification);
    engineStatus.setState (s);

    if (++refreshCounter % 10 == 0)
        presetBar.update();
}

} // namespace zygote

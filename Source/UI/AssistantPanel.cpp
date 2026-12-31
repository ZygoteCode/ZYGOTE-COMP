#include "UI/AssistantPanel.h"

#include "Utilities/AssistantController.h"

namespace zygote::ui
{
namespace
{
    using Phase = AssistantController::Phase;
    juce::String plusMinus() { return juce::String (juce::CharPointer_UTF8 ("\xc2\xb1")); }
} // namespace

/** One choice: its name, whether it is set now, and three measures with bars (shorter is better in the first two). */
class AssistantPanel::Card final : public juce::Button
{
public:
    Card (const juce::String& name, juce::Colour c) : juce::Button (name), accent (c) { setWantsKeyboardFocus (true); }

    void show (const dsp::Assistant::Measures* m, bool isSet, const juce::String& why)
    {
        available = m != nullptr;
        if (available)
            measures = *m;
        note = why;
        setToggleState (isSet, juce::dontSendNotification);
        setEnabled (available);
        setDescription (available ? "Loudness wanders by " + juce::String (measures.spreadDb, 1) + " dB, pumping " + juce::String (measures.pumping, 1)
                                        + " steps per second, mean reduction " + juce::String (measures.meanReductionDb, 1) + " dB" + (isSet ? ", set now" : "")
                                  : note);
        repaint();
    }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        const bool set = getToggleState();
        g.setColour (set ? colours::panelRaised.brighter (0.06f) : over && available ? colours::panelRaised : colours::panel);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (set ? accent : over && available ? accent.withAlpha (0.55f) : colours::panelEdge);
        g.drawRoundedRectangle (r, 6.0f, set ? 1.8f : 1.0f);
        if (hasKeyboardFocus (true))
        {
            g.setColour (colours::textPrimary.withAlpha (0.5f));
            g.drawRoundedRectangle (r.reduced (3.0f), 4.0f, 0.8f);
        }
        r = r.reduced (9.0f, 5.0f).translated (0.0f, down ? 1.0f : 0.0f);
        const float k = juce::jlimit (0.85f, 1.5f, (float) getHeight() / 104.0f);

        auto title = r.removeFromTop (16.0f * k);
        g.setFont (font (12.5f * k, true));
        g.setColour (available ? (set ? accent : colours::textPrimary) : colours::textMuted);
        g.drawText (getName(), title, juce::Justification::centredLeft);
        if (set)
        {
            g.setFont (font (10.0f * k, true));
            g.drawText ("SET", title, juce::Justification::centredRight);
        }
        if (! available)
        {
            g.setFont (font (11.0f * k));
            g.setColour (colours::textMuted);
            g.drawFittedText (note, r.toNearestInt(), juce::Justification::centredLeft, 4);
            return;
        }
        r.removeFromTop (3.0f * k);
        const float rowH = r.getHeight() / 3.0f;
        auto row = [&] (const char* name, const juce::String& value, double part, juce::Colour colour) {
            auto line = r.removeFromTop (rowH);
            auto bar = line.removeFromBottom (juce::jmax (3.0f, rowH * 0.2f)).withTrimmedTop (0.5f);
            g.setFont (font (10.5f * k));
            g.setColour (colours::textSecondary);
            g.drawText (name, line, juce::Justification::centredLeft);
            g.setFont (font (11.5f * k, true));
            g.setColour (colours::textPrimary);
            g.drawText (value, line, juce::Justification::centredRight);
            g.setColour (colours::panelEdge);
            g.fillRoundedRectangle (bar, 1.5f);
            g.setColour (colour);
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (2.0f, bar.getWidth() * (float) juce::jlimit (0.0, 1.0, part))), 1.5f);
        };
        row ("Uneven", plusMinus() + juce::String (measures.spreadDb, 1) + " dB", measures.spreadDb / 5.0, colours::loudness);
        row ("Pumping", juce::String (measures.pumping, 1) + " /s", measures.pumping / 2.5, colours::plosive);
        row ("Reduction", juce::String (measures.meanReductionDb, 1) + " dB", measures.meanReductionDb / 12.0, colours::leveler);
    }

private:
    juce::Colour accent;
    dsp::Assistant::Measures measures;
    bool available = false;
    juce::String note;
};

//==================================================================================================
AssistantPanel::AssistantPanel (AssistantController& c) : assistant (c)
{
    setTitle ("Assistant");
    listenButton.setTooltip ("Listens to 15 s of the voice while it plays (pauses are left out), then tries some twenty settings of its own "
                             "engine on what it heard and proposes up to three. Nothing leaves the computer and nothing changes until you choose.");
    listenButton.setTitle ("Listen");
    listenButton.onClick = [this] {
        const auto phase = assistant.getPhase();
        if (phase == Phase::Listening || phase == Phase::Trying)
            assistant.stop();
        else
            assistant.listen();
        update();
    };
    addAndMakeVisible (listenButton);

    const char* names[] = { "YOURS", "NATURAL", "EVEN", "FORWARD" };
    const juce::Colour accents[] = { colours::metalLight, colours::lift, colours::accent, colours::peak };
    const char* tips[] = { "Your own settings, as they were when the trials began.",
                           "The light hand: evens out what stands out and leaves the rest to the performer.",
                           "The most even voice that does not pump.",
                           "Even and dense: the voice stays in front of a mix." };
    for (int i = 0; i < 4; ++i)
    {
        auto& card = cards[(size_t) i];
        card = std::make_unique<Card> (names[i], accents[i]);
        card->setTooltip (juce::String (tips[i]) + " Click to set it, at the loudness you have now; one step of UNDO.\n"
                          "Uneven: how far the loudness wanders. Pumping: steps of gain that are heard by themselves. Reduction: mean while there is a voice.");
        card->onClick = [this, i] {
            assistant.apply (i == 0 ? AssistantController::kYours : i - 1);
            update();
        };
        addChildComponent (*card);
    }
}

AssistantPanel::~AssistantPanel() = default;

void AssistantPanel::resized()
{
    auto r = getLocalBounds().reduced (0, 4);
    auto left = r.removeFromLeft (juce::jlimit (130, 230, getWidth() / 7));
    listenButton.setBounds (left.removeFromTop (juce::roundToInt (left.getHeight() * 0.42f)));
    left.removeFromTop (juce::jmax (5, left.getHeight() / 10));
    progressArea = left;
    r.removeFromLeft (14);
    const int cardW = juce::jmin (150 * getHeight() / 100, (int) (r.getWidth() * 0.138f)), gap = 6;
    auto right = r.removeFromRight (4 * cardW + 3 * gap);
    for (auto& card : cards)
    {
        card->setBounds (right.removeFromLeft (cardW));
        right.removeFromLeft (gap);
    }
    r.removeFromRight (12);
    textArea = r;
}

void AssistantPanel::refreshCards()
{
    const bool ready = assistant.getPhase() == Phase::Ready;
    for (auto& card : cards)
        card->setVisible (ready);
    if (! ready)
        return;
    const auto& a = assistant.getResult();
    if (! a.diagnosis().enoughVoice)
    {
        for (auto& card : cards)
            card->setVisible (false);
        return;
    }
    cards[0]->show (&a.current(), chosen == AssistantController::kYours, {});
    for (int kind = 0; kind < dsp::Assistant::kNumKinds; ++kind)
    {
        const auto& p = a.proposals()[(size_t) kind];
        cards[(size_t) kind + 1]->show (p.valid ? &p.measures : nullptr, chosen == kind, p.note);
    }
}

void AssistantPanel::update()
{
    const auto phase = assistant.getPhase();
    const juce::String text (phase == Phase::Listening ? "STOP" : phase == Phase::Trying ? "CANCEL" : phase == Phase::Ready ? "LISTEN AGAIN" : "LISTEN");
    if (listenButton.getButtonText() != text)
        listenButton.setButtonText (text);
    listenButton.setColour (juce::TextButton::buttonOnColourId, colours::plosive);
    listenButton.setToggleState (phase == Phase::Listening, juce::dontSendNotification);

    const int now = assistant.getChosen();
    if (assistant.getChangeCount() != seen || now != chosen)
    {
        seen = assistant.getChangeCount();
        chosen = now;
        refreshCards();
        repaint();
    }
    if (const double p = assistant.getProgress(); p != shownProgress)
    {
        shownProgress = p;
        repaint (progressArea);
    }
}

juce::String AssistantPanel::caption() const
{
    switch (assistant.getPhase())
    {
        case Phase::Listening:
            return assistant.getSecondsKept() > 0.0 ? juce::String (assistant.getSecondsKept(), 1) + " of 15 s of voice" : juce::String ("Waiting for a voice");
        case Phase::Trying:
            return "Trying settings: " + juce::String (juce::roundToInt (100.0 * assistant.getProgress())) + " %";
        case Phase::Ready:
            return "Click a card to hear it";
        case Phase::Idle:
            break;
    }
    return "15 s of voice";
}

juce::StringArray AssistantPanel::sentences() const
{
    switch (assistant.getPhase())
    {
        case Phase::Listening:
            return { "Play the voice, or sing or speak as you will in the recording. Pauses are left out by themselves.",
                     "Choose a passage with soft and loud phrases: the settings are made for what is heard now." };
        case Phase::Trying:
            return { "Running some twenty settings of this engine over what was heard, and measuring each one: how even the voice gets, how much the "
                     "gain is heard moving, how far the background comes up.",
                     "Meanwhile the plug-in goes on working as it is set." };
        case Phase::Ready:
        {
            juce::StringArray s;
            for (const auto& line : assistant.getResult().diagnosis().lines)
                s.add (juce::String (juce::CharPointer_UTF8 (line.c_str())).replace ("+-", plusMinus()));
            return s;
        }
        case Phase::Idle:
            break;
    }
    if (assistant.getMessage().isNotEmpty())
        return { assistant.getMessage() };
    return { "Press LISTEN and play the voice. The assistant keeps 15 s of it, tries some twenty settings of this engine on it and measures what "
             "each one does to the voice. It proposes up to three, at the loudness you have now.",
             "It knows no style and has no taste: it finds what is most even without being heard at work. Your ears choose." };
}

void AssistantPanel::paint (juce::Graphics& g)
{
    const float k = juce::jlimit (0.85f, 1.5f, (float) getHeight() / 112.0f);
    {
        auto r = progressArea.toFloat();
        const auto bar = r.removeFromTop (6.0f * k);
        g.setColour (colours::panelEdge);
        g.fillRoundedRectangle (bar, 3.0f * k);
        const auto phase = assistant.getPhase();
        const float p = phase == Phase::Ready ? 0.0f : (float) assistant.getProgress();
        if (p > 0.0f)
        {
            g.setColour (phase == Phase::Listening ? colours::plosive : colours::accent);
            g.fillRoundedRectangle (bar.withWidth (juce::jmax (bar.getHeight(), bar.getWidth() * p)), 3.0f * k);
        }
        g.setFont (font (11.5f * k));
        g.setColour (colours::textSecondary);
        g.drawFittedText (caption(), r.withTrimmedTop (4.0f * k).removeFromTop (32.0f * k).toNearestInt(), juce::Justification::centredTop, 2);
    }

    // The sentences, as large as they fit. Without cards they have the whole width.
    auto area = textArea.toFloat();
    if (! cards[0]->isVisible())
        area.setRight ((float) getWidth() - 12.0f);
    const auto lines = sentences();
    juce::TextLayout layout;
    for (float size = 13.0f * k; size >= 9.0f; size -= 0.5f)
    {
        juce::AttributedString text;
        text.setLineSpacing (1.0f);
        text.setWordWrap (juce::AttributedString::byWord);
        for (int i = 0; i < lines.size(); ++i)
            text.append (lines[i] + (i + 1 < lines.size() ? "\n" : ""), font (size), i == 0 ? colours::textPrimary : colours::textSecondary);
        layout.createLayout (text, area.getWidth());
        if (layout.getHeight() <= area.getHeight())
            break;
    }
    layout.draw (g, area.withTrimmedTop (juce::jmax (0.0f, 0.5f * (area.getHeight() - layout.getHeight()))));
}

} // namespace zygote::ui

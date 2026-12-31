#pragma once

#include "UI/Theme.h"

#include <array>

namespace zygote
{
class AssistantController;
}

namespace zygote::ui
{
/** The ASSISTANT page: LISTEN with its progress, what was found in plain sentences, and up to four cards to compare:
    the user's own settings and the proposals, each with what it measured on the recording. A click on a card sets it. */
class AssistantPanel final : public juce::Component
{
public:
    explicit AssistantPanel (AssistantController& controller);
    ~AssistantPanel() override;

    void resized() override;
    void paint (juce::Graphics&) override;
    /** Called by the editor ten times a second while the page is shown. */
    void update();

private:
    class Card;
    void refreshCards();
    [[nodiscard]] juce::String caption() const;
    [[nodiscard]] juce::StringArray sentences() const;

    AssistantController& assistant;
    juce::TextButton listenButton { "LISTEN" };
    std::array<std::unique_ptr<Card>, 4> cards; // yours, natural, even, forward
    juce::Rectangle<int> progressArea, textArea;
    double shownProgress = -1.0;
    int seen = -1, chosen = -3;
};

} // namespace zygote::ui

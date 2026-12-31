#pragma once

#include "UI/Controls.h"
#include "UI/Theme.h"

#include <vector>

namespace zygote
{
class TakeController;
}

namespace zygote::ui
{
/** The TAKE page: READ TAKE / STOP, CLEAR and USE TAKE; the take on the host's timeline (loudness as it was read and
    as it comes out, the gains worked out from it, the parts still missing, the playhead); one sentence on what is
    going on. */
class TakePanel final : public juce::Component
{
public:
    TakePanel (TakeController& controller, juce::AudioProcessorValueTreeState& state);

    void resized() override;
    void paint (juce::Graphics&) override;
    /** Called by the editor ten times a second while the page is shown. */
    void update (bool takeInUse);

private:
    void rebuild();
    void paintTimeline (juce::Graphics& g) const;
    [[nodiscard]] juce::String statusText (bool takeInUse) const;
    [[nodiscard]] float xOf (double seconds) const;

    TakeController& take;
    juce::AudioProcessorValueTreeState& state;
    juce::TextButton readButton { "READ TAKE" }, clearButton { "CLEAR" };
    Toggle useTake;
    juce::Label status;
    juce::Rectangle<int> view;

    /** One pixel column of the timeline. */
    struct Column
    {
        float before = -120.0f, after = -120.0f, delivery = 0.0f, distance = 0.0f;
        bool read = false;
    };
    std::vector<Column> columns;
    double firstSecond = 0.0, lastSecond = 0.0;
    float lowestGain = 0.0f, highestGain = 0.0f, highestDistance = 0.0f, restGain = 0.0f, loudest = -20.0f;
    bool hasDelivery = false, hasDistance = false;
    double playhead = -1.0;
    int seen = -1, strangerCount = 0;
};

} // namespace zygote::ui

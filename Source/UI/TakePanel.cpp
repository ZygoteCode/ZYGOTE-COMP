#include "UI/TakePanel.h"

#include "Parameters/ParameterLayout.h"
#include "Utilities/TakeController.h"

namespace zygote::ui
{
namespace
{
    juce::String clock (double seconds)
    {
        const int s = juce::jmax (0, (int) std::floor (seconds));
        return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
    }
    juce::String signedDb (float v) { return (v >= 0.05f ? "+" : "") + juce::String (v, 1); }
} // namespace

TakePanel::TakePanel (TakeController& c, juce::AudioProcessorValueTreeState& s)
    : take (c), state (s),
      useTake (s, params::id::useTake, "USE TAKE",
               "Use the gains worked out from the take wherever it was read. Off: loudness and distance work live, as if nothing "
               "had been read (to compare the two).")
{
    setTitle ("Take");
    readButton.setTooltip ("Reads the take once while the host plays it. Then the whole take is known in advance: the gains of LOUDNESS, of "
                           "the LOUDNESS TARGET and of DISTANCE are right from the first syllable and move where it is least heard. "
                           "Changing those controls later works the gains out again without another reading.");
    readButton.setTitle ("Read take");
    clearButton.setTooltip ("Forgets what was read. LOUDNESS, LOUDNESS TARGET and DISTANCE work live again.");
    clearButton.setTitle ("Clear take");
    readButton.onClick = [this] {
        const auto phase = take.getPhase();
        if (phase == TakeController::Phase::Armed || phase == TakeController::Phase::Reading)
            take.stopReading();
        else
            take.startReading();
        update (false);
    };
    clearButton.onClick = [this] {
        take.clear();
        update (false);
    };
    status.setJustificationType (juce::Justification::centredLeft);
    status.setColour (juce::Label::textColourId, colours::textSecondary);
    status.setMinimumHorizontalScale (0.75f);
    for (juce::Component* child : std::initializer_list<juce::Component*> { &readButton, &clearButton, &useTake, &status })
        addAndMakeVisible (child);
}

void TakePanel::resized()
{
    auto r = getLocalBounds().reduced (0, 4);
    auto buttons = r.removeFromLeft (juce::jlimit (130, 230, getWidth() / 7));
    const int gap = juce::jmax (4, r.getHeight() / 18), h = (buttons.getHeight() - 2 * gap) / 3;
    readButton.setBounds (buttons.removeFromTop (h));
    buttons.removeFromTop (gap);
    clearButton.setBounds (buttons.removeFromTop (h));
    buttons.removeFromTop (gap);
    useTake.setBounds (buttons.removeFromTop (h));
    r.removeFromLeft (12);
    status.setBounds (r.removeFromRight (getWidth() / 4));
    r.removeFromRight (10);
    view = r;
    seen = -1; // the columns follow the width
}

float TakePanel::xOf (double seconds) const
{
    return (float) juce::jmap (seconds, firstSecond, juce::jmax (firstSecond + 0.01, lastSecond), (double) view.getX() + 8.0, (double) view.getRight() - 8.0);
}

void TakePanel::rebuild()
{
    const auto& store = take.getTake();
    const auto& frames = store.all();
    const auto* plan = take.getPlan();
    const int width = juce::jmax (1, view.getWidth() - 16);
    columns.assign ((size_t) width, {});
    const double tick = store.tickSamples() / juce::jmax (1.0, store.sampleRate());
    firstSecond = (double) store.firstTick() * tick;
    lastSecond = firstSecond + (double) frames.size() * tick;
    hasDelivery = plan != nullptr && plan->hasDelivery;
    hasDistance = plan != nullptr && plan->hasDistance;
    lowestGain = highestGain = highestDistance = 0.0f;
    restGain = plan != nullptr ? (float) plan->restDb : 0.0f;
    loudest = -60.0f;
    bool any = false;
    for (size_t i = 0; i < frames.size(); ++i)
    {
        const auto& f = frames[i];
        if (! f.hasInput)
            continue;
        auto& c = columns[juce::jmin (columns.size() - 1, i * columns.size() / frames.size())];
        float after = f.out.loudnessDb;
        if (plan != nullptr)
        {
            const auto k = store.firstTick() + (std::int64_t) i - plan->firstTick;
            const bool inside = k >= 0 && k < (std::int64_t) plan->known.size();
            if (inside && hasDelivery)
            {
                c.delivery = plan->deliveryDb[(size_t) k];
                after += c.delivery;
                if (f.in.usable)
                {
                    lowestGain = any ? juce::jmin (lowestGain, c.delivery) : c.delivery;
                    highestGain = any ? juce::jmax (highestGain, c.delivery) : c.delivery;
                    any = true;
                }
            }
            if (inside && hasDistance)
            {
                c.distance = plan->distanceDb[(size_t) k];
                after += c.distance - f.in.distanceDb;
                highestDistance = juce::jmax (highestDistance, c.distance);
            }
        }
        c.before = juce::jmax (c.before, f.out.loudnessDb);
        c.after = juce::jmax (c.after, after);
        c.read = true;
        loudest = juce::jmax (loudest, f.out.loudnessDb, after);
    }
}

void TakePanel::update (bool takeInUse)
{
    using Phase = TakeController::Phase;
    const auto phase = take.getPhase();
    const bool busy = phase == Phase::Armed || phase == Phase::Reading;
    const juce::String text (busy ? "STOP READING" : "READ TAKE");
    if (readButton.getButtonText() != text)
        readButton.setButtonText (text);
    readButton.setToggleState (busy, juce::dontSendNotification);
    readButton.setColour (juce::TextButton::buttonOnColourId, colours::plosive);
    clearButton.setEnabled (phase != Phase::Empty);

    const double now = take.getPlayheadSeconds();
    if (take.getChangeCount() != seen || now != playhead)
    {
        if (take.getChangeCount() != seen)
        {
            seen = take.getChangeCount();
            rebuild();
        }
        playhead = now;
        repaint (view);
    }
    // The playhead is where the take was read, yet the plan is not in use: another audio plays there.
    const auto* plan = take.getPlan();
    const bool inside = plan != nullptr && take.isPlaying() && now >= 0.0
                        && plan->isKnown ((std::int64_t) std::floor (now * take.getTake().sampleRate() / plan->samplesPerTick));
    const bool wanted = state.getRawParameterValue (params::id::useTake)->load() >= 0.5f && (hasDelivery || hasDistance);
    strangerCount = inside && wanted && ! takeInUse && phase == Phase::Ready ? strangerCount + 1 : 0;
    status.setText (statusText (takeInUse), juce::dontSendNotification);
}

juce::String TakePanel::statusText (bool takeInUse) const
{
    using Phase = TakeController::Phase;
    if (take.isTimelineMissing())
        return "This host does not say where its playhead is, so a take cannot be read here. Everything else works live.";
    switch (take.getPhase())
    {
        case Phase::Empty:
            return "Press READ TAKE and play the take once, from start to end. After that every phrase is known in advance: the gain is "
                   "right from the first syllable.";
        case Phase::Armed:
            return "Now press play in the host, at the start of the take. It is read while you listen to it.";
        case Phase::Reading:
            return "Reading: " + clock (take.getSecondsRead()) + " so far. Stop the playback when the take is over; what is already read stays.";
        case Phase::Solving:
            return "Working out the gains for the whole take...";
        case Phase::Ready:
            break;
    }
    juce::String s = clock (take.getSecondsRead()) + " read.  ";
    if (hasDelivery)
        s << "Loudness " << signedDb (lowestGain) << " to " << signedDb (highestGain) << " dB.  ";
    if (hasDistance)
        s << (highestDistance >= 0.05f ? "Distance up to +" + juce::String (highestDistance, 1) + " dB.  " : juce::String ("No passage sounds distant.  "));
    if (! hasDelivery && ! hasDistance)
        return s + "No control uses it yet: turn up LOUDNESS or DISTANCE, or choose a LOUDNESS TARGET on the DELIVERY page.";
    if (state.getRawParameterValue (params::id::useTake)->load() < 0.5f)
        return s + "USE TAKE is off: the gains work live.";
    if (strangerCount >= 10)
        return s + "What plays here is not what was read: the gains work live. Read this part again.";
    return s + (takeInUse ? "In use." : "Used wherever it was read; elsewhere the gains work live.");
}

void TakePanel::paint (juce::Graphics& g)
{
    drawPanel (g, view.toFloat(), 6.0f);
    paintTimeline (g);
}

void TakePanel::paintTimeline (juce::Graphics& g) const
{
    auto r = view.toFloat().reduced (8.0f, 5.0f);
    if (r.getWidth() < 10.0f)
        return;
    if (take.getTake().isEmpty())
    {
        g.setColour (colours::textMuted);
        g.setFont (font (13.0f));
        g.drawText (take.getPhase() == TakeController::Phase::Armed ? "Waiting for playback" : "No take read", r, juce::Justification::centred);
        return;
    }

    auto labels = r.removeFromBottom (12.0f);
    const auto levels = r.removeFromTop (r.getHeight() * 0.56f);
    r.removeFromTop (3.0f);
    const auto gains = r;
    const float top = loudest + 2.0f, bottom = top - 46.0f;
    auto yLevel = [&] (float db) { return juce::jmap (juce::jlimit (bottom, top, db), bottom, top, levels.getBottom(), levels.getY()); };
    auto yGain = [&] (float db) { return juce::jmap (juce::jlimit (-12.0f, 12.0f, db), -12.0f, 12.0f, gains.getBottom(), gains.getY()); };

    // Loudness as it was read: filled; as it comes out: a line. What was not read stays dark and striped.
    const float x0 = r.getX();
    for (size_t i = 0; i < columns.size(); ++i)
    {
        const auto& c = columns[i];
        const float x = x0 + (float) i;
        if (! c.read)
        {
            g.setColour (colours::panelEdge.withAlpha (i % 6 < 2 ? 0.45f : 0.0f));
            g.fillRect (x, levels.getY(), 1.0f, gains.getBottom() - levels.getY());
            continue;
        }
        g.setColour (colours::textMuted.withAlpha (0.45f));
        g.fillRect (juce::Rectangle<float> (x, yLevel (c.before), 1.0f, levels.getBottom() - yLevel (c.before)));
    }
    g.setColour (colours::panelEdge);
    g.drawHorizontalLine ((int) yGain (0.0f), gains.getX(), gains.getRight());

    auto line = [&] (auto value, juce::Colour colour, float thickness) {
        juce::Path p;
        bool open = false;
        for (size_t i = 0; i < columns.size(); ++i)
        {
            if (! columns[i].read)
            {
                open = false;
                continue;
            }
            const float x = x0 + (float) i, y = value (columns[i]);
            if (open)
                p.lineTo (x, y);
            else
                p.startNewSubPath (x, y);
            open = true;
        }
        g.setColour (colour);
        g.strokePath (p, juce::PathStrokeType (thickness));
    };
    if (hasDelivery || hasDistance)
        line ([&] (const Column& c) { return yLevel (c.after); }, colours::textPrimary.withAlpha (0.85f), 1.2f);
    if (hasDistance)
        line ([&] (const Column& c) { return yGain (c.distance); }, colours::distance, 1.6f);
    if (hasDelivery) // around the gain that is the same for the whole take
        line ([&] (const Column& c) { return yGain (c.delivery - restGain); }, colours::loudness, 1.6f);

    g.setFont (font (10.0f));
    g.setColour (colours::textMuted);
    g.drawText (clock (firstSecond), labels, juce::Justification::centredLeft);
    g.drawText (clock (lastSecond), labels, juce::Justification::centredRight);
    auto middle = labels.withSizeKeepingCentre (juce::jmin (330.0f, labels.getWidth() * 0.7f), labels.getHeight());
    struct Item
    {
        const char* text;
        juce::Colour colour;
        bool shown;
    };
    const Item items[] = { { "READ", colours::textMuted, true }, { "RESULT", colours::textPrimary, hasDelivery || hasDistance },
                           { "LOUDNESS GAIN", colours::loudness, hasDelivery }, { "DISTANCE GAIN", colours::distance, hasDistance } };
    for (const auto& it : items)
    {
        if (! it.shown)
            continue;
        g.setColour (it.colour);
        g.fillRoundedRectangle (middle.getX(), middle.getCentreY() - 3.0f, 6.0f, 6.0f, 1.5f);
        g.setColour (colours::textSecondary);
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), it.text);
        g.drawText (it.text, middle.withTrimmedLeft (10.0f).withWidth (w + 4.0f), juce::Justification::centredLeft);
        middle.removeFromLeft (w + 24.0f);
    }

    if (playhead >= firstSecond && playhead <= lastSecond)
    {
        g.setColour (colours::accent);
        g.fillRect (juce::Rectangle<float> (xOf (playhead) - 0.75f, levels.getY(), 1.5f, gains.getBottom() - levels.getY()));
    }
}

} // namespace zygote::ui

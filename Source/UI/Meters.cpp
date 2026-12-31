#include "UI/Meters.h"

namespace zygote::ui
{
namespace
{
    constexpr float kLevelMinDb = -60.0f, kLevelMaxDb = 6.0f, kGrMaxDb = 24.0f;
    constexpr float kFallDbPerSecond = 24.0f, kHoldSeconds = 1.5f;
} // namespace

//==================================================================================================
LevelMeter::LevelMeter (const juce::String& t, Kind k) : title (t), kind (k)
{
    setTitle (t);
    setDescription (k == Kind::Level ? "Peak level meter in dBFS" : "Total gain reduction meter in dB");
    setInterceptsMouseClicks (false, false);
}

void LevelMeter::push (float left, float right, int numChannels, float dt)
{
    channels = juce::jlimit (1, 2, numChannels);
    for (int c = 0; c < 2; ++c)
    {
        const float target = (kind == Kind::Level) ? gainToDb (c == 0 ? left : right) : (c == 0 ? left : 0.0f);
        float& d = display[(std::size_t) c];
        if (kind == Kind::Level)
            d = (target > d) ? target : juce::jmax (target, d - kFallDbPerSecond * dt);
        else
            d = (target > d) ? target : juce::jmax (target, d - kFallDbPerSecond * dt);
        float& h = hold[(std::size_t) c];
        float& ht = holdTimer[(std::size_t) c];
        if (d >= h)
        {
            h = d;
            ht = kHoldSeconds;
        }
        else if ((ht -= dt) <= 0.0f)
        {
            h = juce::jmax (d, h - kFallDbPerSecond * dt);
        }
    }
    repaint();
}

float LevelMeter::dbToY (float db, juce::Rectangle<float> r) const
{
    if (kind == Kind::Level)
        return juce::jmap (juce::jlimit (kLevelMinDb, kLevelMaxDb, db), kLevelMinDb, kLevelMaxDb, r.getBottom(), r.getY());
    return juce::jmap (juce::jlimit (0.0f, kGrMaxDb, db), 0.0f, kGrMaxDb, r.getY(), r.getBottom());
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (colours::textSecondary);
    g.setFont (font (12.0f, true));
    g.drawText (title, r.removeFromTop (18.0f), juce::Justification::centred);

    auto scale = r.removeFromLeft (24.0f);
    auto bars = r.reduced (2.0f, 4.0f);
    drawPanel (g, bars.expanded (2.0f, 4.0f), 4.0f);

    // Scale ticks.
    g.setFont (font (10.0f));
    const float ticksLevel[] = { 6, 0, -6, -12, -18, -24, -36, -48, -60 };
    const float ticksGr[] = { 0, 3, 6, 9, 12, 18, 24 };
    auto drawTick = [&] (float db) {
        const float y = dbToY (db, bars);
        g.setColour (colours::panelEdge);
        g.drawHorizontalLine ((int) y, bars.getX(), bars.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ((int) db), scale.withY (y - 6.0f).withHeight (12.0f), juce::Justification::centredRight);
    };
    if (kind == Kind::Level)
        for (float t : ticksLevel) drawTick (t);
    else
        for (float t : ticksGr) drawTick (t);

    const int n = (kind == Kind::Level) ? channels : 1;
    const float gap = 3.0f;
    const float w = (bars.getWidth() - gap * (float) (n - 1)) / (float) n;
    for (int c = 0; c < n; ++c)
    {
        auto bar = juce::Rectangle<float> (bars.getX() + (float) c * (w + gap), bars.getY(), w, bars.getHeight());
        if (kind == Kind::Level)
        {
            const float y = dbToY (display[(std::size_t) c], bar);
            juce::ColourGradient grad (colours::meterHigh, bar.getX(), dbToY (0.0f, bar), colours::meterLow, bar.getX(),
                                       bar.getBottom(), false);
            grad.addColour (0.25, colours::meterMid);
            g.setGradientFill (grad);
            g.fillRect (bar.withTop (y));
            g.setColour (colours::textPrimary.withAlpha (0.8f));
            g.fillRect (bar.withY (dbToY (hold[(std::size_t) c], bar) - 1.0f).withHeight (2.0f));
        }
        else
        {
            const float y = dbToY (display[0], bar);
            g.setColour (colours::peak.withAlpha (0.9f));
            g.fillRect (bar.withBottom (y));
            g.setColour (colours::textPrimary.withAlpha (0.8f));
            g.fillRect (bar.withY (dbToY (hold[0], bar) - 1.0f).withHeight (2.0f));
        }
    }
}

//==================================================================================================
DynamicsView::DynamicsView()
{
    setTitle ("Dynamics view");
    setDescription ("Scrolling history of input and output level and of each gain contribution: "
                    "leveler, peak control, sibilance, plosive, lift, syllable, distance and loudness gain");
    setInterceptsMouseClicks (false, false);
}

void DynamicsView::push (const Frame& f)
{
    ring[(std::size_t) writePos] = f;
    writePos = (writePos + 1) % kCapacity;
    count = juce::jmin (count + 1, kCapacity);
}

void DynamicsView::paint (juce::Graphics& g)
{
    auto full = getLocalBounds().toFloat();
    drawPanel (g, full, 8.0f);
    auto r = full.reduced (10.0f, 8.0f);
    auto legend = r.removeFromTop (16.0f);
    auto levelLane = r.removeFromTop (r.getHeight() * 0.52f);
    r.removeFromTop (4.0f);
    auto sylLane = r.removeFromTop (r.getHeight() * 0.36f); // H / I: bidirectional, +-12 dB
    r.removeFromTop (4.0f);
    auto grLane = r;

    // Legend.
    struct Item { const char* text; juce::Colour c; };
    const Item items[] = { { "IN", colours::textMuted }, { "OUT", colours::textPrimary }, { "LEVELER", colours::leveler },
                           { "PEAK", colours::peak }, { "SIBILANCE", colours::sibilance }, { "PLOSIVE", colours::plosive },
                           { "LIFT", colours::lift }, { "SYLLABLE", colours::syllable }, { "DISTANCE", colours::distance },
                           { "LOUDNESS", colours::loudness } };
    g.setFont (font (11.0f, true));
    float lx = legend.getX();
    for (const auto& it : items)
    {
        g.setColour (it.c);
        g.fillRoundedRectangle (lx, legend.getCentreY() - 4.0f, 8.0f, 8.0f, 2.0f);
        g.setColour (colours::textSecondary);
        const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), it.text);
        g.drawText (it.text, juce::Rectangle<float> (lx + 12.0f, legend.getY(), tw + 4.0f, legend.getHeight()), juce::Justification::centredLeft);
        lx += 12.0f + tw + 14.0f;
    }

    // Grid.
    g.setFont (font (10.0f));
    for (float db : { 0.0f, -12.0f, -24.0f, -36.0f, -48.0f })
    {
        const float y = juce::jmap (db, -60.0f, 0.0f, levelLane.getBottom(), levelLane.getY());
        g.setColour (colours::panelEdge.withAlpha (0.7f));
        g.drawHorizontalLine ((int) y, levelLane.getX(), levelLane.getRight());
        g.setColour (colours::textMuted);
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (levelLane.getRight() - 28.0f, y - 12.0f, 28.0f, 11.0f), juce::Justification::centredRight);
    }
    for (float db : { 6.0f, 12.0f, 18.0f })
    {
        const float y = juce::jmap (db, 0.0f, 24.0f, grLane.getY(), grLane.getBottom());
        g.setColour (colours::panelEdge.withAlpha (0.7f));
        g.drawHorizontalLine ((int) y, grLane.getX(), grLane.getRight());
        g.setColour (colours::textMuted);
        g.drawText ("-" + juce::String ((int) db), juce::Rectangle<float> (grLane.getRight() - 28.0f, y - 12.0f, 28.0f, 11.0f), juce::Justification::centredRight);
    }
    g.setColour (colours::textMuted);
    g.drawHorizontalLine ((int) grLane.getY(), grLane.getX(), grLane.getRight());

    // Syllable / distance lane: zero line in the middle, boosts up, cuts down, +-12 dB.
    const float sylZero = sylLane.getCentreY();
    g.setColour (colours::panelEdge.withAlpha (0.7f));
    for (float db : { -6.0f, 6.0f })
        g.drawHorizontalLine ((int) juce::jmap (db, -12.0f, 12.0f, sylLane.getBottom(), sylLane.getY()), sylLane.getX(), sylLane.getRight());
    g.setColour (colours::textMuted);
    g.drawHorizontalLine ((int) sylZero, sylLane.getX(), sylLane.getRight());
    g.drawText ("+6", juce::Rectangle<float> (sylLane.getRight() - 28.0f, juce::jmap (6.0f, -12.0f, 12.0f, sylLane.getBottom(), sylLane.getY()) - 12.0f, 28.0f, 11.0f), juce::Justification::centredRight);
    g.drawText ("-6", juce::Rectangle<float> (sylLane.getRight() - 28.0f, juce::jmap (-6.0f, -12.0f, 12.0f, sylLane.getBottom(), sylLane.getY()) + 1.0f, 28.0f, 11.0f), juce::Justification::centredRight);

    if (count < 2)
        return;

    const float colW = 2.0f;
    const int visible = juce::jmin (count, (int) (levelLane.getWidth() / colW));
    auto frameAt = [this] (int back) -> const Frame& { return ring[(std::size_t) ((writePos - 1 - back + kCapacity) % kCapacity)]; };
    auto yLevel = [&] (float db) { return juce::jmap (juce::jlimit (-60.0f, 0.0f, db), -60.0f, 0.0f, levelLane.getBottom(), levelLane.getY()); };
    auto yGr = [&] (float db) { return juce::jmap (juce::jlimit (0.0f, 24.0f, db), 0.0f, 24.0f, grLane.getY(), grLane.getBottom()); };

    juce::Path inArea, outLine;
    inArea.startNewSubPath (levelLane.getRight(), levelLane.getBottom());
    for (int i = 0; i < visible; ++i)
    {
        const float x = levelLane.getRight() - (float) i * colW;
        const auto& f = frameAt (i);
        inArea.lineTo (x, yLevel (f.inDb));
        if (i == 0)
            outLine.startNewSubPath (x, yLevel (f.outDb));
        else
            outLine.lineTo (x, yLevel (f.outDb));
    }
    inArea.lineTo (levelLane.getRight() - (float) (visible - 1) * colW, levelLane.getBottom());
    inArea.closeSubPath();
    g.setColour (colours::textMuted.withAlpha (0.35f));
    g.fillPath (inArea);
    g.setColour (colours::textPrimary.withAlpha (0.9f));
    g.strokePath (outLine, juce::PathStrokeType (1.4f));

    // Stacked gain-reduction contributions (downwards) and lift (upwards marker).
    for (int i = 0; i < visible; ++i)
    {
        const float x = levelLane.getRight() - (float) (i + 1) * colW;
        const auto& f = frameAt (i);
        float acc = 0.0f;
        auto stack = [&] (float v, juce::Colour c) {
            if (v <= 0.01f)
                return;
            g.setColour (c.withAlpha (0.85f));
            g.fillRect (juce::Rectangle<float> (x, yGr (acc), colW, yGr (acc + v) - yGr (acc)));
            acc += v;
        };
        stack (f.grLeveler, colours::leveler);
        stack (f.grPeak, colours::peak);
        stack (f.grSibilance, colours::sibilance);
        stack (f.grPlosive, colours::plosive);
        if (f.lift > 0.05f)
        {
            g.setColour (colours::lift.withAlpha (0.9f));
            g.fillRect (juce::Rectangle<float> (x, grLane.getY() - juce::jmin (6.0f, f.lift), colW, juce::jmin (6.0f, f.lift)));
        }

        auto ySyl = [&] (float db) { return juce::jmap (juce::jlimit (-12.0f, 12.0f, db), -12.0f, 12.0f, sylLane.getBottom(), sylLane.getY()); };
        g.setColour (colours::syllable.withAlpha (0.85f));
        if (f.syllableBoost > 0.05f)
            g.fillRect (juce::Rectangle<float> (x, ySyl (f.syllableBoost), colW, sylZero - ySyl (f.syllableBoost)));
        if (f.syllableCut > 0.05f)
            g.fillRect (juce::Rectangle<float> (x, sylZero, colW, ySyl (-f.syllableCut) - sylZero));
        if (f.distanceGain > 0.05f)
        {
            g.setColour (colours::distance);
            g.fillRect (juce::Rectangle<float> (x, ySyl (f.distanceGain) - 1.0f, colW, 2.0f));
        }
        if (f.loudnessOn)
        {
            g.setColour (colours::loudness);
            g.fillRect (juce::Rectangle<float> (x, ySyl (f.phraseGain) - 1.0f, colW, 2.0f));
        }
    }
}

//==================================================================================================
EngineStatus::EngineStatus()
{
    setTitle ("Adaptive engine status");
    setInterceptsMouseClicks (false, false);
}

void EngineStatus::setState (const State& s)
{
    state = s;
    const float targets[] = { s.voiceActive ? 1.0f : 0.0f, s.articulation, s.sibilance, s.plosive, s.syllable, s.distance };
    for (std::size_t i = 0; i < glow.size(); ++i)
        glow[i] = juce::jmax (targets[i], glow[i] * 0.85f); // short visual decay so brief events stay visible
    setDescription (juce::String ("Voice ") + (s.voiceActive ? "active" : "pause") + ", phrase level "
                    + juce::String (s.phraseLevelDb, 1) + " dB, floor " + juce::String (s.floorDb, 1) + " dB");
    repaint();
}

void EngineStatus::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawPanel (g, r, 6.0f);
    r = r.reduced (10.0f, 4.0f);
    struct Led { const char* name; juce::Colour c; };
    const Led leds[] = { { "VOICE", colours::lift }, { "ARTICULATION", colours::articulation },
                         { "SIBILANCE", colours::sibilance }, { "PLOSIVE", colours::plosive },
                         { "SYLLABLE", colours::syllable }, { "DISTANCE", colours::distance } };
    constexpr int numLeds = (int) std::size (leds);
    const float infoW = juce::jmin (380.0f, r.getWidth() * 0.42f);
    auto info = r.removeFromRight (infoW);
    const float slot = r.getWidth() / (float) numLeds;
    g.setFont (font (11.0f, true));
    for (int i = 0; i < numLeds; ++i)
    {
        auto s = r.withX (r.getX() + slot * (float) i).withWidth (slot);
        const auto dot = juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ s.getX() + 8.0f, s.getCentreY() });
        const float a = glow[(std::size_t) i];
        g.setColour (leds[i].c.withAlpha (0.15f + 0.85f * a));
        g.fillEllipse (dot);
        if (a > 0.3f)
        {
            g.setColour (leds[i].c.withAlpha (0.25f * a));
            g.fillEllipse (dot.expanded (4.0f));
        }
        g.setColour (a > 0.3f ? colours::textPrimary : colours::textMuted);
        g.drawText (leds[i].name, s.withTrimmedLeft (18.0f), juce::Justification::centredLeft);
    }
    g.setFont (font (11.5f));
    g.setColour (colours::textSecondary);
    juce::String text = "PHRASE " + (state.phraseLevelDb > -119.0f ? juce::String (state.phraseLevelDb, 1) + " dB" : juce::String ("--"))
                        + "   FLOOR " + (state.floorDb > -109.0f ? juce::String (state.floorDb, 1) + " dB" : juce::String ("--"));
    if (state.autoGainOn)
        text << "   GAIN +" << juce::String (state.autoGainDb, 1) << " dB";
    if (state.distanceOn)
        text << "   DIST +" << juce::String (state.distanceGainDb, 1) << " dB" << (state.distancePinned ? " (LEARNED)" : "");
    if (state.takeInUse)
        text << "   TAKE";
    if (state.latencySamples > 0)
        text << "   LATENCY " << juce::String (1000.0 * state.latencySamples / state.sampleRate, 1) << " ms";
    if (state.autoText.isNotEmpty())
        text = state.autoText + "   " + text;
    g.drawText (text, info, juce::Justification::centredRight);
}

} // namespace zygote::ui

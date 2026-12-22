#include "Utilities/AutoController.h"

#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

namespace zygote
{
namespace
{
    const juce::Identifier kAutoEnabled { "autoEnabled" };
    const juce::Identifier kAutoAmount { "autoAmount" };
    // What AUTO adapts: 1 = up to v0.3 (dynamics, de-ess, plosive, lift, sidechain HPF); 2 (v0.4) also
    // Syllable and Distance. A session saved by an older version gets scope 1 when it is loaded (the
    // processor sets it), so with AUTO on it sounds as it did; switching AUTO on again, or a new
    // instance, gives scope 2.
    const juce::Identifier kAutoScope { "autoScope" };
} // namespace

AutoController::AutoController (ZygoteCompProcessor& p) : processor (p) {}

void AutoController::setEnabled (bool shouldBeEnabled)
{
    auto& tree = processor.getValueTreeState().state;
    if (shouldBeEnabled && ! (bool) tree.getProperty (kAutoEnabled, false))
        tree.setProperty (kAutoScope, 2, nullptr);
    tree.setProperty (kAutoEnabled, shouldBeEnabled, nullptr);
    if (shouldBeEnabled)
        lastWritten.clear(); // current values become the reference for override detection
}

bool AutoController::isEnabled() const
{
    return (bool) processor.getValueTreeState().state.getProperty (kAutoEnabled, false);
}

void AutoController::setAmount (float amount01)
{
    processor.getValueTreeState().state.setProperty (kAutoAmount, juce::jlimit (0.0f, 1.0f, amount01), nullptr);
}

float AutoController::getAmount() const
{
    return (float) (double) processor.getValueTreeState().state.getProperty (kAutoAmount, 1.0);
}

void AutoController::restartAnalysis()
{
    processor.requestVoiceStatisticsReset();
    last = {};
}

void AutoController::computeRecommendation()
{
    dsp::VoiceStats stats;
    processor.readVoiceStatistics (stats);
    auto* modeParam = processor.getValueTreeState().getParameter (params::id::mode);
    const auto mode = (dsp::AvdaMode) juce::roundToInt (modeParam->convertFrom0to1 (modeParam->getValue()));
    last = dsp::recommendSettings (stats, mode);
}

void AutoController::update()
{
    computeRecommendation();
    // The continuous adaptation is not an edit of the user's: undo / redo do not record it.
    const EditHistory::ScopedIgnore notAnEdit (&processor.getEditHistory());
    if (isEnabled() && last.confidence >= 0.5)
        apply (false);
}

void AutoController::resetToRecommended()
{
    computeRecommendation();
    overridden.clear();
    lastWritten.clear();
    if (last.confidence > 0.0)
        apply (true);
}

void AutoController::apply (bool force)
{
    auto* modeParam = processor.getValueTreeState().getParameter (params::id::mode);
    const auto base = dsp::modeDefaults ((dsp::AvdaMode) juce::roundToInt (modeParam->convertFrom0to1 (modeParam->getValue())));
    const auto& r = last.parameters;
    const double a = force ? 1.0 : (double) getAmount();
    auto blend = [a] (double from, double to) { return from + a * (to - from); };

    writeParameter (params::id::threshold, blend (base.thresholdDb, r.thresholdDb), 1.5, force);
    writeParameter (params::id::ratio, blend (base.ratio, r.ratio), 0.25, force);
    writeParameter (params::id::deEss, blend (base.deEssDb, r.deEssDb), 1.0, force);
    writeParameter (params::id::sibilance, blend (base.sibilance, r.sibilance), 0.1, force);
    writeParameter (params::id::plosive, blend (base.plosive, r.plosive), 0.1, force);
    writeParameter (params::id::plosiveCut, blend (base.plosiveCutDb, r.plosiveCutDb), 1.5, force);
    writeParameter (params::id::lift, blend (base.liftDb, r.liftDb), 1.0, force);
    writeParameter (params::id::sidechainHpf, blend (base.sidechainHpfHz, r.sidechainHpfHz), 10.0, force);
    if (getScope() >= 2)
    {
        writeParameter (params::id::syllable, blend (base.syllable, r.syllable), 0.05, force);
        writeParameter (params::id::distance, blend (base.distance, r.distance), 0.05, force);
    }
}

int AutoController::getScope() const
{
    return (int) processor.getValueTreeState().state.getProperty (kAutoScope, 2);
}

void AutoController::writeParameter (const char* id, double target, double hysteresis, bool force)
{
    auto* p = processor.getValueTreeState().getParameter (id);
    if (p == nullptr)
        return;
    const juce::String key (id);
    const float current = p->convertFrom0to1 (p->getValue());

    // Manual override: the value moved away from what AUTO last wrote.
    if (! force)
    {
        if (overridden.count (key))
            return;
        if (auto it = lastWritten.find (key); it != lastWritten.end() && std::abs (it->second - current) > 1.0e-3f * (1.0f + std::abs (current)))
        {
            overridden.insert (key);
            return;
        }
        if (std::abs ((double) current - target) < hysteresis)
        {
            lastWritten[key] = current;
            return;
        }
    }
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 ((float) target));
    p->endChangeGesture();
    lastWritten[key] = p->convertFrom0to1 (p->getValue());
}

juce::String AutoController::getStatusText() const
{
    if (! isEnabled())
        return {};
    if (last.confidence < 0.5)
        return "AUTO listening " + juce::String (juce::roundToInt (last.confidence * 200.0)) + " %";
    return "AUTO active" + juce::String (overridden.empty() ? "" : " (" + juce::String ((int) overridden.size()) + " manual)");
}

} // namespace zygote

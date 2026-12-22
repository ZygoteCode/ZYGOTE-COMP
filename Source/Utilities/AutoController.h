#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/AVDA/VoiceAnalyzer.h"

#include <map>
#include <set>

namespace zygote
{
class ZygoteCompProcessor;

/** AUTO mode (docs/DSP_MATHEMATICS.md section 9), message thread only.

    - Reads the voice statistics published by the DSP and computes recommended settings.
    - When enabled, applies them to a fixed set of parameters with hysteresis, only after enough
      active voice has been analysed (confidence >= 0.5), blending between the mode's suggested
      values and the recommendation by the Auto Amount.
    - Manual override: a parameter the user changes is never touched again by AUTO until
      "Reset to recommended" is used.
    - Parameter changes go through the normal smoothed parameter path, so transitions are
      click-free. The user can switch AUTO off at any time; nothing else changes then. */
class AutoController
{
public:
    explicit AutoController (ZygoteCompProcessor& processor);

    void setEnabled (bool shouldBeEnabled);
    [[nodiscard]] bool isEnabled() const;
    void setAmount (float amount01);
    [[nodiscard]] float getAmount() const;

    /** Call periodically (about every 500 ms). */
    void update();
    /** Applies the full recommendation now and clears every manual override. */
    void resetToRecommended();
    /** Forgets the statistics gathered so far (e.g. when the source changes). */
    void restartAnalysis();

    [[nodiscard]] const dsp::Recommendation& getLastRecommendation() const noexcept { return last; }
    [[nodiscard]] juce::String getStatusText() const;
    [[nodiscard]] bool isOverridden (const juce::String& parameterId) const { return overridden.count (parameterId) > 0; }
    /** 1: the parameters AUTO adapted up to v0.3; 2 (v0.4): also Syllable and Distance. */
    [[nodiscard]] int getScope() const;

private:
    void computeRecommendation();
    void apply (bool force);
    void writeParameter (const char* id, double target, double hysteresis, bool force);

    ZygoteCompProcessor& processor;
    dsp::Recommendation last;
    std::map<juce::String, float> lastWritten;
    std::set<juce::String> overridden;
};

} // namespace zygote

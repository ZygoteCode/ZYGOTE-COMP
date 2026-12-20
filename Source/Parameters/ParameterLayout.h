#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "DSP/AVDA/AvdaParameters.h"

namespace zygote::params
{
/** Stable parameter identifiers. NEVER rename or reuse an ID: hosts store automation and
    sessions by ID. The integer passed to juce::ParameterID is the parameter's version hint. */
namespace id
{
    inline constexpr const char* mode          = "mode";
    inline constexpr const char* amount        = "amount";
    inline constexpr const char* threshold     = "threshold";
    inline constexpr const char* ratio         = "ratio";
    inline constexpr const char* knee          = "knee";
    inline constexpr const char* attack        = "attack";
    inline constexpr const char* release       = "release";
    inline constexpr const char* peakCeiling   = "peakCeiling";
    inline constexpr const char* articulation  = "articulation";
    inline constexpr const char* sibilance     = "sibilance";
    inline constexpr const char* deEss         = "deEss";
    inline constexpr const char* sibilanceFreq = "sibilanceFreq";
    inline constexpr const char* plosive       = "plosive";
    inline constexpr const char* plosiveCut    = "plosiveCut";
    inline constexpr const char* plosiveFreq   = "plosiveFreq";
    inline constexpr const char* phraseMemory  = "phraseMemory";
    inline constexpr const char* lift          = "lift";
    inline constexpr const char* sidechainHpf  = "sidechainHpf";
    inline constexpr const char* autoGain      = "autoGain";
    inline constexpr const char* character     = "character";
    inline constexpr const char* drive         = "drive";
    inline constexpr const char* inputGain     = "inputGain";
    inline constexpr const char* outputGain    = "outputGain";
    inline constexpr const char* mix           = "mix";
    inline constexpr const char* bypass        = "bypass";
} // namespace id

/** Version of the saved state layout (stored as an attribute; used to migrate old sessions). */
inline constexpr int kStateVersion = 1;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

/** Cached raw-value pointers, read once per audio block into DSP parameters (RT-safe). */
class ParameterReader
{
public:
    explicit ParameterReader (juce::AudioProcessorValueTreeState& state);
    [[nodiscard]] dsp::AvdaParameters read() const noexcept;

private:
    std::atomic<float>* mode {};
    std::atomic<float>* amount {};
    std::atomic<float>* threshold {};
    std::atomic<float>* ratio {};
    std::atomic<float>* knee {};
    std::atomic<float>* attack {};
    std::atomic<float>* release {};
    std::atomic<float>* peakCeiling {};
    std::atomic<float>* articulation {};
    std::atomic<float>* sibilance {};
    std::atomic<float>* deEss {};
    std::atomic<float>* sibilanceFreq {};
    std::atomic<float>* plosive {};
    std::atomic<float>* plosiveCut {};
    std::atomic<float>* plosiveFreq {};
    std::atomic<float>* phraseMemory {};
    std::atomic<float>* lift {};
    std::atomic<float>* sidechainHpf {};
    std::atomic<float>* autoGain {};
    std::atomic<float>* character {};
    std::atomic<float>* drive {};
    std::atomic<float>* inputGain {};
    std::atomic<float>* outputGain {};
    std::atomic<float>* mix {};
    std::atomic<float>* bypass {};
};

/** Writes the user-parameter values suggested by a mode (AvdaParameters) into the state, as
    host-visible parameter changes. Call from the message thread only. */
void applyModeDefaults (juce::AudioProcessorValueTreeState& state, dsp::AvdaMode mode);

} // namespace zygote::params

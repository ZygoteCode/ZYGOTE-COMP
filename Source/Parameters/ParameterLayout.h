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
    // v0.2: H syllable-synchronous gain, I distance compensation, lookahead
    inline constexpr const char* syllable            = "syllable";
    inline constexpr const char* syllableTarget      = "syllableTarget";
    inline constexpr const char* syllableMaxBoost    = "syllableMaxBoost";
    inline constexpr const char* syllableMaxCut      = "syllableMaxCut";
    inline constexpr const char* syllableSpeed       = "syllableSpeed";
    inline constexpr const char* syllableSensitivity = "syllableSensitivity";
    inline constexpr const char* syllableContext     = "syllableContext";
    inline constexpr const char* syllableTolerance   = "syllableTolerance";
    inline constexpr const char* distance            = "distance";
    inline constexpr const char* distanceMaxGain     = "distanceMaxGain";
    inline constexpr const char* distanceResponse    = "distanceResponse";
    inline constexpr const char* distanceGuard       = "distanceGuard";
    inline constexpr const char* proximityRestore    = "proximityRestore";
    inline constexpr const char* lookahead           = "lookahead";
    // v0.3: breath control, room (late-reverberation) reduction, delivery loudness and true peak
    inline constexpr const char* breath              = "breath";
    inline constexpr const char* room                = "room";
    inline constexpr const char* loudnessTarget      = "loudnessTarget";
    inline constexpr const char* truePeak            = "truePeak";
    inline constexpr const char* truePeakCeiling     = "truePeakCeiling";
    // v0.4: monitoring (difference listening, loudness-matched bypass) and the external side-chain
    inline constexpr const char* delta               = "delta";
    inline constexpr const char* bypassMatch         = "bypassMatch";
    inline constexpr const char* externalSidechain   = "externalSidechain";
    // v0.5: smart loudness with its noise guard; whether the gains of a take that was read are used
    inline constexpr const char* loudness            = "loudness";
    inline constexpr const char* noiseGuard          = "noiseGuard";
    inline constexpr const char* useTake             = "useTake";
} // namespace id

/** Version of the saved state layout (stored as an attribute; used to migrate old sessions).
    2 (v0.2.0): adds the H / I / lookahead parameters and the learned distance reference.
    3 (v0.3.0): adds breath, room, loudness target, true peak and true-peak ceiling.
    4 (v0.4.0): adds delta, bypass match, external side-chain and the A/B compare slots.
    5 (v0.5.0): adds smart loudness, noise guard, use take, the take that was read and the last delivery gain. */
inline constexpr int kStateVersion = 5;

/** Lookahead choices (index -> milliseconds). Index 0 = Off (zero latency). */
inline constexpr float kLookaheadMs[] = { 0.0f, 5.0f, 10.0f, 20.0f, 30.0f, 40.0f };
inline constexpr int kNumLookaheadChoices = (int) std::size (kLookaheadMs);

/** True for parameters that presets neither store nor apply: bypass and the monitoring switches
    (delta, bypass match), the external side-chain (routing), the lookahead and the true-peak
    switch, which set the plugin latency (engineering choices for the session, not part of a
    sound), and the use of the take that was read (it belongs to this recording). A/B compare
    leaves the same parameters alone. */
bool isExcludedFromPresets (const juce::String& parameterId);

/** True for the monitoring switches (bypass, delta, bypass match): undo and A/B leave them alone. */
bool isMonitoringParameter (const juce::String& parameterId);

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
    std::atomic<float>* syllable {};
    std::atomic<float>* syllableTarget {};
    std::atomic<float>* syllableMaxBoost {};
    std::atomic<float>* syllableMaxCut {};
    std::atomic<float>* syllableSpeed {};
    std::atomic<float>* syllableSensitivity {};
    std::atomic<float>* syllableContext {};
    std::atomic<float>* syllableTolerance {};
    std::atomic<float>* distance {};
    std::atomic<float>* distanceMaxGain {};
    std::atomic<float>* distanceResponse {};
    std::atomic<float>* distanceGuard {};
    std::atomic<float>* proximityRestore {};
    std::atomic<float>* lookahead {};
    std::atomic<float>* breath {};
    std::atomic<float>* room {};
    std::atomic<float>* loudnessTarget {};
    std::atomic<float>* truePeak {};
    std::atomic<float>* truePeakCeiling {};
    std::atomic<float>* delta {};
    std::atomic<float>* bypassMatch {};
    std::atomic<float>* externalSidechain {};
    std::atomic<float>* loudness {};
    std::atomic<float>* noiseGuard {};
};

/** Writes the user-parameter values suggested by a mode (AvdaParameters) into the state, as
    host-visible parameter changes. Call from the message thread only. */
void applyModeDefaults (juce::AudioProcessorValueTreeState& state, dsp::AvdaMode mode);

} // namespace zygote::params

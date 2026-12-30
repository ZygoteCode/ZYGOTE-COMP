#include "Parameters/ParameterLayout.h"

namespace zygote::params
{
namespace
{
    using juce::AudioParameterFloatAttributes;
    using juce::NormalisableRange;
    using juce::ParameterID;

    juce::String formatDb (float v, int) { return juce::String (v, 1) + " dB"; }
    juce::String formatPercent (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }
    juce::String formatMs (float v, int) { return v < 10.0f ? juce::String (v, 2) + " ms" : juce::String (v, 1) + " ms"; }
    juce::String formatRatio (float v, int) { return juce::String (v, v < 10.0f ? 2 : 1) + ":1"; }
    juce::String formatSeconds (float v, int) { return juce::String (v, 2) + " s"; }
    juce::String formatCut (float v, int) { return v < 0.05f ? juce::String ("Off") : "-" + juce::String (v, 1) + " dB"; }
    juce::String formatDbtp (float v, int) { return juce::String (v, 1) + " dBTP"; }
    juce::String formatTarget (float v, int)
    {
        // Where the syllables meet: 0 % = the weak syllables' level, 100 % = the strong ones'.
        const int pct = juce::roundToInt (v * 100.0f);
        if (pct <= 2)
            return "Weak";
        if (pct >= 98)
            return "Strong";
        if (pct == 50)
            return "Typical";
        return juce::String (pct) + " %";
    }
    juce::String formatHz (float v, int)
    {
        return v >= 1000.0f ? juce::String (v / 1000.0f, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
    }

    NormalisableRange<float> skewed (float lo, float hi, float centre, float step = 0.0f)
    {
        NormalisableRange<float> r (lo, hi, step);
        r.setSkewForCentre (centre);
        return r;
    }

    void addFloat (juce::AudioProcessorValueTreeState::ParameterLayout& layout, const char* pid, const char* name,
                   NormalisableRange<float> range, float defaultValue, juce::String (*fmt) (float, int), const char* label,
                   int versionHint = 1)
    {
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            ParameterID { pid, versionHint }, name, range, defaultValue,
            AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction (fmt)));
    }
} // namespace

bool isExcludedFromPresets (const juce::String& parameterId)
{
    return isMonitoringParameter (parameterId) || parameterId == id::lookahead || parameterId == id::truePeak
        || parameterId == id::externalSidechain || parameterId == id::useTake;
}

bool isMonitoringParameter (const juce::String& parameterId)
{
    return parameterId == id::bypass || parameterId == id::delta || parameterId == id::bypassMatch;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto d = dsp::modeDefaults (dsp::AvdaMode::Studio);

    juce::StringArray modes;
    for (int m = 0; m < dsp::kNumModes; ++m)
        modes.add (dsp::modeName ((dsp::AvdaMode) m));
    layout.add (std::make_unique<juce::AudioParameterChoice> (ParameterID { id::mode, 1 }, "Mode", modes,
                                                              (int) dsp::AvdaMode::Studio));

    addFloat (layout, id::amount, "Amount", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.amount, formatPercent, "");
    addFloat (layout, id::threshold, "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.01f), (float) d.thresholdDb, formatDb, "dB");
    addFloat (layout, id::ratio, "Ratio", skewed (1.0f, 20.0f, 4.0f, 0.01f), (float) d.ratio, formatRatio, "");
    addFloat (layout, id::knee, "Knee", NormalisableRange<float> (0.0f, 24.0f, 0.1f), (float) d.kneeDb, formatDb, "dB");
    addFloat (layout, id::attack, "Attack", skewed (0.1f, 100.0f, 10.0f, 0.01f), (float) d.attackMs, formatMs, "ms");
    addFloat (layout, id::release, "Release", skewed (10.0f, 2000.0f, 200.0f, 0.1f), (float) d.releaseMs, formatMs, "ms");
    addFloat (layout, id::peakCeiling, "Peak Ceiling", NormalisableRange<float> (0.0f, 30.0f, 0.1f), (float) d.peakCeilingDb, formatDb, "dB");
    addFloat (layout, id::articulation, "Articulation", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.articulation, formatPercent, "");
    addFloat (layout, id::sibilance, "Sibilance Protection", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.sibilance, formatPercent, "");
    addFloat (layout, id::deEss, "De-Ess", NormalisableRange<float> (0.0f, 12.0f, 0.1f), (float) d.deEssDb, formatDb, "dB");
    addFloat (layout, id::sibilanceFreq, "Sibilance Freq", skewed (3000.0f, 12000.0f, 6000.0f, 1.0f), (float) d.sibilanceFreqHz, formatHz, "Hz");
    addFloat (layout, id::plosive, "Plosive Protection", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.plosive, formatPercent, "");
    addFloat (layout, id::plosiveCut, "Plosive Cut", NormalisableRange<float> (0.0f, 18.0f, 0.1f), (float) d.plosiveCutDb, formatDb, "dB");
    addFloat (layout, id::plosiveFreq, "Plosive Freq", skewed (60.0f, 300.0f, 150.0f, 1.0f), (float) d.plosiveFreqHz, formatHz, "Hz");
    addFloat (layout, id::phraseMemory, "Phrase Memory", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.phraseMemory, formatPercent, "");
    addFloat (layout, id::lift, "Lift", NormalisableRange<float> (0.0f, 12.0f, 0.1f), (float) d.liftDb, formatDb, "dB");
    addFloat (layout, id::sidechainHpf, "Sidechain HPF", skewed (20.0f, 300.0f, 80.0f, 1.0f), (float) d.sidechainHpfHz, formatHz, "Hz");
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::autoGain, 1 }, "Auto Gain", d.autoGain));
    juce::StringArray characters;
    for (int c = 0; c < (int) dsp::CharacterType::Count; ++c)
        characters.add (dsp::characterName ((dsp::CharacterType) c));
    layout.add (std::make_unique<juce::AudioParameterChoice> (ParameterID { id::character, 1 }, "Character", characters, 0));
    addFloat (layout, id::drive, "Drive", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, formatPercent, "");
    addFloat (layout, id::inputGain, "Input Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, formatDb, "dB");
    addFloat (layout, id::outputGain, "Output Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, formatDb, "dB");
    addFloat (layout, id::mix, "Mix", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f, formatPercent, "");
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::bypass, 1 }, "Bypass", false));

    // v0.2 (version hint 2). Defaults keep every new engine off, so sessions and presets saved
    // with v0.1 sound exactly as before.
    addFloat (layout, id::syllable, "Syllable", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.syllable, formatPercent, "", 2);
    addFloat (layout, id::syllableTarget, "Syllable Target", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.syllableTarget, formatTarget, "", 2);
    addFloat (layout, id::syllableMaxBoost, "Syllable Max Boost", NormalisableRange<float> (0.0f, 12.0f, 0.1f), (float) d.syllableMaxBoostDb, formatDb, "dB", 2);
    addFloat (layout, id::syllableMaxCut, "Syllable Max Cut", NormalisableRange<float> (0.0f, 12.0f, 0.1f), (float) d.syllableMaxCutDb, formatDb, "dB", 2);
    addFloat (layout, id::syllableSpeed, "Syllable Speed", skewed (2.0f, 50.0f, 10.0f, 0.1f), (float) d.syllableSpeedMs, formatMs, "ms", 2);
    addFloat (layout, id::syllableSensitivity, "Syllable Sensitivity", NormalisableRange<float> (2.0f, 12.0f, 0.1f), (float) d.syllableSensitivityDb, formatDb, "dB", 2);
    layout.add (std::make_unique<juce::AudioParameterInt> (ParameterID { id::syllableContext, 2 }, "Syllable Context", 3, 25,
                                                           d.syllableContext,
                                                           juce::AudioParameterIntAttributes().withStringFromValueFunction (
                                                               [] (int v, int) { return juce::String (v) + " syl"; })));
    addFloat (layout, id::syllableTolerance, "Syllable Tolerance", NormalisableRange<float> (0.0f, 6.0f, 0.1f), (float) d.syllableToleranceDb, formatDb, "dB", 2);
    addFloat (layout, id::distance, "Distance", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.distance, formatPercent, "", 2);
    addFloat (layout, id::distanceMaxGain, "Distance Max Gain", NormalisableRange<float> (0.0f, 18.0f, 0.1f), (float) d.distanceMaxGainDb, formatDb, "dB", 2);
    addFloat (layout, id::distanceResponse, "Distance Response", skewed (0.2f, 5.0f, 1.0f, 0.01f), (float) d.distanceResponseS, formatSeconds, "s", 2);
    addFloat (layout, id::distanceGuard, "Effort Guard", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.distanceGuard, formatPercent, "", 2);
    addFloat (layout, id::proximityRestore, "Proximity Restore", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.proximityRestore, formatPercent, "", 2);
    juce::StringArray lookaheads;
    for (float ms : kLookaheadMs)
        lookaheads.add (ms <= 0.0f ? juce::String ("Off") : juce::String (juce::roundToInt (ms)) + " ms");
    layout.add (std::make_unique<juce::AudioParameterChoice> (ParameterID { id::lookahead, 2 }, "Lookahead", lookaheads, 0));

    // v0.3 (version hint 3): every new stage starts off, so earlier sessions and presets sound as saved.
    addFloat (layout, id::breath, "Breath", NormalisableRange<float> (0.0f, 20.0f, 0.1f), (float) d.breathDb, formatCut, "dB", 3);
    addFloat (layout, id::room, "Room Reduction", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.room, formatPercent, "", 3);
    juce::StringArray targets { "Off" };
    for (int t = 1; t < dsp::kNumLoudnessTargets; ++t)
        targets.add (juce::String (juce::roundToInt (dsp::kLoudnessTargetLufs[t])) + " LUFS");
    layout.add (std::make_unique<juce::AudioParameterChoice> (ParameterID { id::loudnessTarget, 3 }, "Loudness Target", targets, 0));
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::truePeak, 3 }, "True Peak", false));
    addFloat (layout, id::truePeakCeiling, "True Peak Ceiling", NormalisableRange<float> (-9.0f, 0.0f, 0.1f), -1.0f, formatDbtp, "dBTP", 3);
    // v0.4 (version hint 4): monitoring and routing switches, all off by default.
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::delta, 4 }, "Delta", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::bypassMatch, 4 }, "Bypass Match", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::externalSidechain, 4 }, "External Side-Chain", false));
    // v0.5 (version hint 5). Smart loudness starts off (0 %: the engine of 0.4.1); the guard only works with it, and
    // the switch for the take means nothing until one has been read.
    addFloat (layout, id::loudness, "Smart Loudness", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.loudness, formatPercent, "", 5);
    addFloat (layout, id::noiseGuard, "Noise Guard", NormalisableRange<float> (0.0f, 1.0f, 0.001f), (float) d.noiseGuard, formatPercent, "", 5);
    layout.add (std::make_unique<juce::AudioParameterBool> (ParameterID { id::useTake, 5 }, "Use Take", true));
    return layout;
}

//==================================================================================================
ParameterReader::ParameterReader (juce::AudioProcessorValueTreeState& s)
{
    auto get = [&s] (const char* pid) {
        auto* p = s.getRawParameterValue (pid);
        jassert (p != nullptr);
        return p;
    };
    mode = get (id::mode);
    amount = get (id::amount);
    threshold = get (id::threshold);
    ratio = get (id::ratio);
    knee = get (id::knee);
    attack = get (id::attack);
    release = get (id::release);
    peakCeiling = get (id::peakCeiling);
    articulation = get (id::articulation);
    sibilance = get (id::sibilance);
    deEss = get (id::deEss);
    sibilanceFreq = get (id::sibilanceFreq);
    plosive = get (id::plosive);
    plosiveCut = get (id::plosiveCut);
    plosiveFreq = get (id::plosiveFreq);
    phraseMemory = get (id::phraseMemory);
    lift = get (id::lift);
    sidechainHpf = get (id::sidechainHpf);
    autoGain = get (id::autoGain);
    character = get (id::character);
    drive = get (id::drive);
    inputGain = get (id::inputGain);
    outputGain = get (id::outputGain);
    mix = get (id::mix);
    bypass = get (id::bypass);
    syllable = get (id::syllable);
    syllableTarget = get (id::syllableTarget);
    syllableMaxBoost = get (id::syllableMaxBoost);
    syllableMaxCut = get (id::syllableMaxCut);
    syllableSpeed = get (id::syllableSpeed);
    syllableSensitivity = get (id::syllableSensitivity);
    syllableContext = get (id::syllableContext);
    syllableTolerance = get (id::syllableTolerance);
    distance = get (id::distance);
    distanceMaxGain = get (id::distanceMaxGain);
    distanceResponse = get (id::distanceResponse);
    distanceGuard = get (id::distanceGuard);
    proximityRestore = get (id::proximityRestore);
    lookahead = get (id::lookahead);
    breath = get (id::breath);
    room = get (id::room);
    loudnessTarget = get (id::loudnessTarget);
    truePeak = get (id::truePeak);
    truePeakCeiling = get (id::truePeakCeiling);
    delta = get (id::delta);
    bypassMatch = get (id::bypassMatch);
    externalSidechain = get (id::externalSidechain);
    loudness = get (id::loudness);
    noiseGuard = get (id::noiseGuard);
}

dsp::AvdaParameters ParameterReader::read() const noexcept
{
    dsp::AvdaParameters p;
    p.mode            = (dsp::AvdaMode) juce::jlimit (0, dsp::kNumModes - 1, juce::roundToInt (mode->load()));
    p.amount          = amount->load();
    p.thresholdDb     = threshold->load();
    p.ratio           = ratio->load();
    p.kneeDb          = knee->load();
    p.attackMs        = attack->load();
    p.releaseMs       = release->load();
    p.peakCeilingDb   = peakCeiling->load();
    p.articulation    = articulation->load();
    p.sibilance       = sibilance->load();
    p.deEssDb         = deEss->load();
    p.sibilanceFreqHz = sibilanceFreq->load();
    p.plosive         = plosive->load();
    p.plosiveCutDb    = plosiveCut->load();
    p.plosiveFreqHz   = plosiveFreq->load();
    p.phraseMemory    = phraseMemory->load();
    p.liftDb          = lift->load();
    p.sidechainHpfHz  = sidechainHpf->load();
    p.autoGain        = autoGain->load() >= 0.5f;
    p.character       = (dsp::CharacterType) juce::jlimit (0, (int) dsp::CharacterType::Count - 1, juce::roundToInt (character->load()));
    p.drive           = drive->load();
    p.inputGainDb     = inputGain->load();
    p.outputGainDb    = outputGain->load();
    p.mix             = mix->load();
    p.bypass          = bypass->load() >= 0.5f;
    p.syllable              = syllable->load();
    p.syllableTarget        = syllableTarget->load();
    p.syllableMaxBoostDb    = syllableMaxBoost->load();
    p.syllableMaxCutDb      = syllableMaxCut->load();
    p.syllableSpeedMs       = syllableSpeed->load();
    p.syllableSensitivityDb = syllableSensitivity->load();
    p.syllableContext       = juce::roundToInt (syllableContext->load());
    p.syllableToleranceDb   = syllableTolerance->load();
    p.distance              = distance->load();
    p.distanceMaxGainDb     = distanceMaxGain->load();
    p.distanceResponseS     = distanceResponse->load();
    p.distanceGuard         = distanceGuard->load();
    p.proximityRestore      = proximityRestore->load();
    p.lookaheadMs           = kLookaheadMs[juce::jlimit (0, kNumLookaheadChoices - 1, juce::roundToInt (lookahead->load()))];
    p.breathDb              = breath->load();
    p.room                  = room->load();
    p.loudnessTarget        = juce::jlimit (0, dsp::kNumLoudnessTargets - 1, juce::roundToInt (loudnessTarget->load()));
    p.truePeak              = truePeak->load() >= 0.5f;
    p.truePeakCeilingDb     = truePeakCeiling->load();
    p.delta                 = delta->load() >= 0.5f;
    p.bypassMatch           = bypassMatch->load() >= 0.5f;
    p.externalSidechain     = externalSidechain->load() >= 0.5f;
    p.loudness              = loudness->load();
    p.noiseGuard            = noiseGuard->load();
    return p;
}

void applyModeDefaults (juce::AudioProcessorValueTreeState& state, dsp::AvdaMode mode)
{
    const auto d = dsp::modeDefaults (mode);
    auto set = [&state] (const char* pid, double value) {
        if (auto* p = state.getParameter (pid))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) value));
    };
    set (id::amount, d.amount);
    set (id::ratio, d.ratio);
    set (id::knee, d.kneeDb);
    set (id::attack, d.attackMs);
    set (id::release, d.releaseMs);
    set (id::peakCeiling, d.peakCeilingDb);
    set (id::articulation, d.articulation);
    set (id::sibilance, d.sibilance);
    set (id::deEss, d.deEssDb);
    set (id::plosive, d.plosive);
    set (id::plosiveCut, d.plosiveCutDb);
    set (id::phraseMemory, d.phraseMemory);
    set (id::lift, d.liftDb);
    // The lookahead (latency) is left as the user set it.
    set (id::syllable, d.syllable);
    set (id::syllableTarget, d.syllableTarget);
    set (id::syllableMaxBoost, d.syllableMaxBoostDb);
    set (id::syllableMaxCut, d.syllableMaxCutDb);
    set (id::syllableSpeed, d.syllableSpeedMs);
    set (id::syllableSensitivity, d.syllableSensitivityDb);
    set (id::syllableContext, d.syllableContext);
    set (id::syllableTolerance, d.syllableToleranceDb);
    set (id::distance, d.distance);
    set (id::distanceMaxGain, d.distanceMaxGainDb);
    set (id::distanceResponse, d.distanceResponseS);
    set (id::distanceGuard, d.distanceGuard);
    set (id::proximityRestore, d.proximityRestore);
    set (id::breath, d.breathDb);
    set (id::room, d.room);
    // Loudness target, smart loudness, noise guard and true peak are delivery settings: left as the user set them.
}

} // namespace zygote::params

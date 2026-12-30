#pragma once

#include <array>
#include <limits>

namespace zygote::dsp
{
/** Per-sample telemetry columns written by AvdaProcessor when a telemetry buffer is supplied
    (used by the offline renderer and the measurement harness). */
enum TelemetryColumn : int
{
    kTelGrLeveler = 0,   // dB, leveler GR after articulation relief
    kTelGrPeak,          // dB, peak engine GR (incl. safety limiter)
    kTelGrBroadband,     // dB, coordinated broadband GR (after budget, before Amount)
    kTelLift,            // dB, upward lift
    kTelGrSibilance,     // dB, split-band sibilance cut
    kTelGrPlosive,       // dB, dynamic low-shelf cut
    kTelConfArticulation,
    kTelConfSibilance,
    kTelConfPlosive,
    kTelActivity,        // 0 / 1
    kTelLowLevel,        // 0..1 breath / low-level state
    kTelLevelerLevel,    // dB, leveler detector level
    kTelFloor,           // dB, noise floor estimate
    kTelPhraseLevel,     // dB, gated phrase level
    kTelTotalGain,       // dB, applied broadband gain incl. Amount, lift and makeup
    kTelDensity,         // 0..1 transient density
    kTelSyllableGain,    // dB, syllable-synchronous gain (before Amount)
    kTelNucleus,         // 0 / 1, inside a syllable nucleus
    kTelDistanceGain,    // dB, distance compensation gain (before Amount)
    kTelDistanceEffort,  // 0..1, vocal-effort evidence of the current level deficit
    kTelDistanceDeficit, // dB, level deficit against the close reference
    kTelDistanceTiltDrop,// dB, tilt reference minus tilt (positive = darker than the reference)
    kTelDistanceTilt,    // dB, tilt (3-8 kHz level minus K-weighted level, noise-cleaned, 1 s of nuclei)
    kTelF0,              // Hz, YIN fundamental frequency (held between 10 ms analyses)
    kTelPeriodicity,     // 0..1, YIN periodicity
    kTelDistancePitchDrop,// semitones, pitch reference minus pitch (positive = lower than the reference)
    kTelDistanceMelodySlope,// dB per semitone, learnt change of level with the melody
    kTelBreath,          // 0..1, breath confidence
    kTelGrBreath,        // dB, breath attenuation applied to the audio (after the global Amount)
    kTelRoomSuppression, // dB, mean attenuation of the room reduction (energy-weighted, last STFT frame)
    kTelRoomT60,         // s, estimated reverberation time
    kTelTargetGain,      // dB, gain of the delivery stage (loudness target, or smart loudness with its phrase gain)
    kTelTruePeakGr,      // dB, true-peak limiter gain reduction
    kTelMomentary,       // LUFS, momentary loudness of the output (updated every 100 ms; -120 until defined)
    kTelPhraseGain,      // dB, smart loudness: gain of this phrase around the gain at rest
    kTelNoiseGuard,      // dB, attenuation of the noise guard
    kTelNumColumns
};

inline constexpr std::array<const char*, kTelNumColumns> kTelemetryNames {
    "gr_leveler", "gr_peak", "gr_broadband", "lift", "gr_sibilance", "gr_plosive",
    "conf_articulation", "conf_sibilance", "conf_plosive", "activity", "low_level",
    "leveler_level", "floor", "phrase_level", "total_gain", "density",
    "syllable_gain", "nucleus", "distance_gain", "distance_effort", "distance_deficit", "distance_tilt_drop",
    "distance_tilt", "f0", "periodicity", "distance_pitch_drop", "distance_melody_slope", "breath", "gr_breath",
    "room_suppression", "room_t60", "target_gain", "tp_gr", "momentary", "phrase_gain", "noise_guard"
};

/** Block summary for meters (filled by every process() call; plain data, no atomics). */
struct BlockTelemetry
{
    float inputPeak[2]  {};
    float outputPeak[2] {};
    float inputRmsDb  = -120.0f;
    float outputRmsDb = -120.0f;
    float grLevelerMax   = 0.0f;
    float grPeakMax      = 0.0f;
    float grBroadbandMax = 0.0f;
    float grSibilanceMax = 0.0f;
    float grPlosiveMax   = 0.0f;
    float liftMean       = 0.0f;
    float confArticulationMax = 0.0f;
    float confSibilanceMax    = 0.0f;
    float confPlosiveMax      = 0.0f;
    float totalGainDb    = 0.0f;   // last sample
    float floorDb        = -120.0f;
    float phraseLevelDb  = -120.0f;
    float autoGainDb     = 0.0f;
    bool  active         = false;

    // H / I engines (values before the global Amount)
    float syllableGainDb    = 0.0f;   // last sample
    float syllableGainMinDb = 0.0f;   // block extremes, for the bidirectional meter
    float syllableGainMaxDb = 0.0f;
    int   syllablesFinished = 0;      // syllables completed in this block
    bool  nucleus           = false;  // last sample
    float distanceGainDb    = 0.0f;   // last sample
    float distanceEffort    = 0.0f;   // last sample
    float distanceDeficitDb = 0.0f;   // last sample
    bool  distancePinned    = false;

    // v0.3
    float grBreathMax       = 0.0f;   // dB, block maximum of the breath attenuation
    float breathConfidence  = 0.0f;   // last sample
    float roomSuppressionDb = 0.0f;   // mean attenuation of the room reduction (last STFT frame)
    float roomT60           = 0.5f;   // s, estimated reverberation time
    float roomT60Confidence = 0.0f;
    bool  roomActive        = false;  // the room reduction is in the audio path
    bool  roomAvailable     = false;  // the lookahead is long enough for it
    // Delivery: output loudness (BS.1770 / EBU R128; NaN while undefined), target gain, true peak.
    float momentaryLufs     = std::numeric_limits<float>::quiet_NaN();
    float shortTermLufs     = std::numeric_limits<float>::quiet_NaN();
    float integratedLufs    = std::numeric_limits<float>::quiet_NaN();
    float loudnessRangeLu   = std::numeric_limits<float>::quiet_NaN();
    float truePeakMaxDbtp   = std::numeric_limits<float>::quiet_NaN();
    float targetGainDb      = 0.0f;
    float truePeakGrMax     = 0.0f;   // dB, block maximum of the true-peak limiter's reduction
    bool  truePeakActive    = false;
    // v0.4
    float matchGainDb       = 0.0f;   // dB, gain of the loudness-matched bypass signal
    bool  sidechainActive   = false;  // the detectors are keyed from the side-chain input
    // v0.5
    float phraseGainDb      = 0.0f;   // dB, smart loudness: gain of this phrase around the gain at rest (last sample)
    float noiseGuardDb      = 0.0f;   // dB, block maximum of the noise guard's attenuation
    bool  smartKnowsVoice   = false;  // smart loudness has heard enough voice to know its usual loudness
    bool  takeInUse         = false;  // the gains of a take that was read are in use
    float deliveryRestDb    = std::numeric_limits<float>::quiet_NaN(); // dB, smart loudness: gain at rest, once measured
};

} // namespace zygote::dsp

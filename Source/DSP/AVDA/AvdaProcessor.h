#pragma once

#include "DSP/AVDA/AvdaParameters.h"
#include "DSP/AVDA/DistanceCompensator.h"
#include "DSP/AVDA/EventDetectors.h"
#include "DSP/AVDA/LevelingEngine.h"
#include "DSP/AVDA/PhraseMemory.h"
#include "DSP/AVDA/SyllableLeveler.h"
#include "DSP/AVDA/BreathControl.h"
#include "DSP/AVDA/VoiceAnalyzer.h"
#include "DSP/Core/DelayLine.h"
#include "DSP/Dynamics/TruePeakLimiter.h"
#include "DSP/Loudness/NoiseGuard.h"
#include "DSP/Loudness/SmartLoudness.h"
#include "DSP/Meters/LoudnessMeter.h"
#include "DSP/Meters/LoudnessTarget.h"
#include "DSP/Meters/Telemetry.h"
#include "DSP/Spectral/LateReverbSuppressor.h"
#include "DSP/Spectral/PitchTracker.h"
#include "DSP/Spectral/ReverbTimeEstimator.h"
#include "DSP/Spectral/Svf.h"
#include "DSP/Take/TakeFrame.h"
#include "DSP/Take/TakePlan.h"

#include <array>
#include <cstdint>

namespace zygote::dsp
{
/** ZYGOTE Adaptive Vocal Dynamics Architecture — top-level processor.

    Signal flow and equations: docs/DSP_MATHEMATICS.md, docs/ARCHITECTURE.md section 2.
    Real-time contract: no allocation, no locks, no I/O, no virtual calls per sample; every
    state is preallocated for up to kMaxChannels channels (delay lines in prepare()). Output does
    not depend on how the host partitions the stream into blocks (control-rate ticks follow a
    global sample counter).
    Latency: 0 samples by default; with the optional lookahead, round(lookaheadMs * fs / 1000)
    samples, reported by getLatencySamples() (dry, mix and bypass paths are delayed alike). */
class AvdaProcessor
{
public:
    static constexpr int kMaxChannels = 2;
    static constexpr int kControlInterval = 16;
    static constexpr double kMaxLookaheadMs = 40.0;

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset() noexcept;

    /** Sets new parameter targets; continuous values are smoothed internally. RT-safe. */
    void setParameters (const AvdaParameters& parameters) noexcept;
    [[nodiscard]] const AvdaParameters& getParameters() const noexcept { return target; }

    /** In-place processing of numChannels (1 or 2) channels. If telemetry is not null it must
        hold numSamples * kTelNumColumns floats and receives one row per sample. An optional
        side-chain (1 or 2 channels, numSamples each) keys the leveler and peak detectors when
        the parameters ask for an external side-chain; without one they keep the input. */
    void process (float* const* channels, int numChannels, int numSamples, float* telemetry = nullptr,
                  const float* const* sidechain = nullptr, int numSidechainChannels = 0) noexcept;

    [[nodiscard]] const BlockTelemetry& getBlockTelemetry() const noexcept { return block; }
    [[nodiscard]] const PlosiveDetector& getPlosiveDetector() const noexcept { return plosiveDetector; }

    /** Voice statistics for the automatic adaptation. readSnapshot() from one non-audio thread. */
    [[nodiscard]] VoiceAnalyzer& getVoiceAnalyzer() noexcept { return analyzer; }
    /** Clears the accumulated statistics (call while not processing, e.g. from prepare/reset). */
    void resetVoiceStatistics() noexcept { analyzer.reset(); }
    /** Current processing latency in samples: the lookahead, plus the true-peak limiter's when it is on. */
    [[nodiscard]] int getLatencySamples() const noexcept { return lookahead + (target.truePeak ? tpLatency : 0); }
    /** Clears the output loudness meter (integrated, range, true-peak maximum). Audio thread only. */
    void resetLoudnessMeter() noexcept { meterResetPending = true; }
    /** Lookahead (samples) the room reduction needs: its STFT latency. */
    [[nodiscard]] int getRoomLatencySamples() const noexcept { return roomLatency; }

    /** Distance compensation references (audio thread only; the plugin relays requests). */
    bool learnDistanceReference() noexcept { return distanceEngine.learnReference(); }
    void restoreDistanceReference (double level, double levelSlow, double tilt, double depth, double pitch) noexcept
    {
        distanceEngine.setPinnedReferences (level, levelSlow, tilt, depth, pitch);
    }
    void releaseDistanceReference() noexcept { distanceEngine.unpin(); }
    [[nodiscard]] const DistanceCompensator& getDistanceCompensator() const noexcept { return distanceEngine; }
    [[nodiscard]] const SyllableLeveler& getSyllableLeveler() const noexcept { return syllableEngine; }

    /** Smart loudness: the gain at rest this voice had the last time with this loudness target (index), so that the
        first phrase does not have to be heard before the gain is right. NaN: unknown. Used when the stage starts. */
    void setKnownDeliveryGain (double restDb, int targetIndex) noexcept
    {
        knownDelivery = restDb;
        knownDeliveryTarget = targetIndex;
    }

    /** READ TAKE (v0.5, DSP_MATHEMATICS 19). All three on the audio thread, before process().
        setTransport: the host's timeline at the first sample of the next block (running = false: stopped, or unknown).
        setTakeQueue: while it is set and the transport runs, one row every 10 ms goes to this queue.
        setTakePlan: gains of a take already read; they replace the live ones where the same audio plays again. The
        plan must stay alive until another one (or none) is set. */
    void setTransport (bool running, std::int64_t hostSample) noexcept;
    void setTakeQueue (TakeQueue* queue) noexcept;
    void setTakePlan (const TakePlan* plan) noexcept;
    /** True while the gains of the plan are in use. */
    [[nodiscard]] bool isTakeInUse() const noexcept { return takeBlend > 0.5; }

    /** Measurement hook (MEASUREMENT_PROTOCOL 4.5/4.7): forces a constant broadband gain
        reduction and disables every adaptive gain so the static audio path can be measured.
        A negative value restores normal operation. Not exposed to the plugin user. */
    void setFrozenGainReductionForTest (double gainReductionDb) noexcept { frozenGrDb = gainReductionDb; }

private:
    struct Smoothed
    {
        double current = 0.0, target = 0.0;
        void snap() noexcept { current = target; }
        void step (double a) noexcept
        {
            current = target + a * (current - target);
            if (std::abs (current - target) < 1.0e-9) // lands exactly, so "off" is bit-exact again
                current = target;
        }
    };

    struct ChannelState
    {
        Svf vlf, lo, body, sib, hi, sidechainHpf, peakHpf;
        Svf brightHp1, brightHp2, brightLp; // 3-8 kHz band of the distance engine's tilt
        Svf keyHpf, keyPeakHpf;             // detector filters of the external side-chain
        Svf kShelfProc, kRlbProc, kShelfDry, kRlbDry; // K-weighting of the processed and bypass signals (Match)
        Svf kShelfIn, kRlbIn, kShelfOut, kRlbOut;
        LowShelf proximityShelf;
        // Lookahead: the audio path reads delayed copies of the analysed signals.
        DelayLine dRaw, dIn, dSib, dLo;
        // Split bands of the room-reduced audio (the analysis bands belong to the original signal).
        Svf sibRoom, loRoom;
        // Bypass signal delayed like the true-peak limiter's output.
        DelayLine dTp;
    };

    void controlTick() noexcept;
    void startFromTake() noexcept;
    void captureTake (const double* before, int numChannels, bool usable, double inputPower, double levelDb, double distanceDb,
                      const PhraseMemory::Output& pm, bool tick) noexcept;
    void updateFilters (bool force) noexcept;
    void applyTargetsToSmoothers() noexcept;
    void snapSmoothers() noexcept;
    void setLookaheadSamples (int samples) noexcept;
    [[nodiscard]] double readDelayed (const DelayLine& line) const noexcept;

    double fs = 48000.0;
    int preparedChannels = 2;
    bool prepared = false;

    AvdaParameters target;
    ModeStrategy strategyTarget = strategyFor (AvdaMode::Studio);

    // Control-rate smoothed parameters.
    Smoothed threshold, slope, knee, ceiling, amount, articulation, sibilance, deEss, plosive, plosiveCut,
        phraseMemory, liftMax, sibFreqLog2, plosiveFreqLog2, hpfFreqLog2;
    // Control-rate smoothed strategy values.
    Smoothed sPeakSlope, sPeakKnee, sAllowance, sMaskWeight, sRelief, sReliefMax, sSafety, sFreeze, sDensityBeta,
        sLiftAlpha, sMemoryGate;
    // Character drives (one per model, so that switching model cross-fades).
    Smoothed fetDrive, transformerDrive;
    std::array<CharacterChannel, kMaxChannels> character {};
    double aParam = 0.0;

    // Per-sample smoothed linear gains and mix.
    double gIn = 1.0, gOut = 1.0, mixNow = 1.0, gInTarget = 1.0, gOutTarget = 1.0, mixTarget = 1.0, aGain = 0.0;
    double bypassMix = 0.0, bypassStep = 0.0;

    std::array<ChannelState, kMaxChannels> ch {};
    double appliedSibFreq = 0.0, appliedPlosiveFreq = 0.0, appliedHpfFreq = 0.0;

    // Linked mean-power envelopes. The fast ones share one symmetric time constant so that ratios
    // between bands are unbiased: peak-riding (fast-attack/slow-release) envelopes would add each
    // band's waveform crest factor to the ratio (found while calibrating the plosive detector:
    // a ~7 dB bias between a harmonic body band and a sinusoidal pop).
    OnePole eVlfFast, eBodyFast, eSibFast, eHiFast;
    OnePole eVlfSlow, eHiSlow, eShortTerm;

    PhraseMemory phrase;
    ArticulationDetector articulationDetector;
    SibilanceDetector sibilanceDetector;
    PlosiveDetector plosiveDetector;
    LevelingEngine leveler;
    PeakEngine peak;
    VoiceAnalyzer analyzer;
    VoiceAnalyzer::Tick pendingTick {};
    double tickVlf = 0.0, tickBody = 0.0, tickHi = 0.0;
    bool tickOnset = false, tickSyllable = false;
    bool breathIdle = false; // Breath off and released: the engine is not run (v0.4.1)
    int tickSamples = 0;

    double cachedAttackMs = -1.0, cachedReleaseMs = -1.0, cachedRmsMs = -1.0, cachedMemTau = -1.0, cachedPeakAttack = -1.0;
    double aPeakRelease = 0.0, aLift = 0.0;
    double lift = 0.0;
    double density = 0.0;
    double lastFreeze = 0.0;
    double prevLevelerPower = 0.0;
    bool pendingEvent = false, prevPeakActive = false;
    std::uint64_t sampleCounter = 0;

    // Auto gain (loudness-based make-up, K-weighting approximation, gated, tau = 10 s).
    double eKIn = 0.0, eKOut = 0.0, aAutoGain = 0.0, autoGainDb = 0.0, autoGainLin = 1.0;
    bool autoGainWasOn = false;

    // H — syllable-synchronous gain, I — distance compensation.
    SyllableLeveler syllableEngine;
    SyllableLeveler::Config syllableConfig {};
    DistanceCompensator distanceEngine;
    DistanceCompensator::Config distanceConfig {};
    OnePole eBodySyl, eHiSyl;   // 15 ms vocalic / HF envelopes for nucleus detection
    OnePole eBrightSyl;         // 15 ms envelope of the 3-8 kHz band (tilt of the distance engine)
    PitchTracker pitchTracker;  // YIN F0 and periodicity (melody of the distance engine, breaths)
    FormantTracker formantTracker; // F1 / F2 vowel cells (vowel normalisation of the distance cues)
    BreathControl breathEngine; // breath attenuation demand (DSP_MATHEMATICS 14)
    OnePole eLoudness;          // 10 ms K-weighted short-term loudness proxy
    double appliedToneDb = 0.0;

    // Lookahead (0 = off): delay of the audio path, crossfaded when it changes, and hold-average
    // shaping of every reduction demand so that it is in place when the event reaches the output.
    int maxLookahead = 0, lookahead = 0, lookaheadFrom = 0;
    double lookaheadFade = 1.0, lookaheadFadeStep = 0.0;
    HoldAverage holdBroadband, holdSibilance, holdPlosive, holdBreath;

    // Room (late-reverberation) reduction, DSP_MATHEMATICS 15: an STFT stage inside the lookahead
    // of the audio path (it needs lookahead >= its latency); the analysis keeps the original signal.
    enum class RoomState : std::uint8_t { Off, Warming, On };
    LateReverbSuppressor roomEngine;
    ReverbTimeEstimator roomT60;
    Smoothed roomAmount;
    RoomState roomState = RoomState::Off;
    int roomLatency = 0, roomWarmup = 0;
    double roomFade = 0.0, roomFadeStep = 0.0;

    // Delivery (DSP_MATHEMATICS 16): loudness target gain, true-peak ceiling, output meter.
    LoudnessMeter outputMeter;
    TruePeakLimiter truePeakLimiter;
    LoudnessTarget loudnessTarget;
    RoomState tpState = RoomState::Off; // same three states as the room stage
    int tpLatency = 0, tpWarmup = 0;
    double tpFade = 0.0;
    bool meterResetPending = false;

    // Monitoring (v0.4). Match: K-weighted power of the processed and of the bypass signal during
    // voice (3 s), the bypass signal scaled to the processed loudness. Delta: crossfade (20 ms)
    // from the processed signal to processed minus bypass.
    double ePowProc = 0.0, ePowDry = 0.0, matchWeight = 0.0, aMatchPower = 0.0, aMatchGain = 0.0;
    double matchGain = 1.0, matchGainTarget = 1.0, deltaMix = 0.0;
    bool matchWasOn = false;

    // Smart loudness (v0.5, DSP_MATHEMATICS 18): takes the place of the loudness-target gain while the parameter is
    // above 0, with the noise guard behind it. At 0 neither runs and the path is the one of 0.4.1, bit for bit.
    TickClock tickClock;
    SmartLoudness smartLoudness;
    NoiseGuard noiseGuard;
    bool smartWasOn = false, guardIdle = true;
    double knownDelivery = std::numeric_limits<double>::quiet_NaN();
    int knownDeliveryTarget = 0;
    DelayLine dUsable; // with lookahead the audio is behind the analysis: its flags are read as many samples late

    // READ TAKE (v0.5, DSP_MATHEMATICS 19).
    bool hostRuns = false, hostJumped = false;
    std::int64_t hostSample = 0;                 // of the sample being processed
    const TakePlan* takePlan = nullptr;
    TakeTrust takeTrust;
    double takeBlend = 0.0, aTake = 0.0;         // 0 = live gains, 1 = those of the plan
    double playedPower = 0.0;                    // of the present tick, against the one that was read
    int playedSamples = 0;
    double distanceUsed = 0.0;                   // distance gain on the audio, for the proximity shelf
    // When a plan comes, goes or is replaced in mid-sound, its gains go on from the ones in use (30 ms).
    const TakePlan* lastGuide = nullptr;
    bool lastGuideDistance = false, lastGuideDelivery = false, takeSwapped = false;
    double distanceStep = 0.0, deliveryStep = 0.0, deliveryUsed = 0.0;
    TakeQueue* takeQueue = nullptr;
    EarLoudness takeEar;
    std::array<KWeightingFilter, kMaxChannels> takeWeighting {};
    struct TakeSums
    {
        int samples = 0, vowel = 0, usable = 0;
        double inputPower = 0.0, level = 0.0, tilt = 0.0, outputPower = 0.0, outputPeak = 0.0;
    } takeSums;

    double frozenGrDb = -1.0;
    BlockTelemetry block;
};

} // namespace zygote::dsp

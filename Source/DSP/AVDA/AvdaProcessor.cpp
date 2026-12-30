#include "DSP/AVDA/AvdaProcessor.h"

#include "DSP/Core/Denormals.h"
#include "DSP/Dynamics/GainComputer.h"

namespace zygote::dsp
{
namespace
{
    constexpr double kButterworthQ = 0.70710678118654752440;
    constexpr double kVlfHz        = 60.0;   // plosive detection band (below the pitch)
    constexpr double kBodyHz       = 600.0;  // body / voicing band
    constexpr double kBodyQ        = 0.5;
    constexpr double kHiHz         = 3000.0; // articulation band
    // Tilt band of the distance engine: fourth-order Butterworth high-pass (Q of its two pole pairs)
    // and second-order low-pass. The steep high-pass keeps the body of a dark vowel out of the band.
    constexpr double kBrightLowHz  = 3000.0;
    constexpr double kBrightHighHz = 8000.0;
    constexpr double kBrightQ1     = 0.54119610014619698440;
    constexpr double kBrightQ2     = 1.30656296487637652786;
    constexpr double kSibQ         = 0.8;
    constexpr double kKShelfHz     = 1500.0; // K-weighting approximation (auto gain only)
    constexpr double kKShelfGain   = 1.58489319246111348520; // +4 dB
    constexpr double kRlbHz        = 38.0;
    constexpr double kRlbQ         = 0.5;
    constexpr double kBudgetDb     = 30.0;
    constexpr double kBudgetKneeDb = 6.0;
    constexpr double kLiftSnrDb    = 25.0;
    constexpr double kParamTauS    = 0.030;
    constexpr double kGainTauS     = 0.010;
    constexpr double kBypassFadeS  = 0.020;
    // Loudness-matched bypass (DSP_MATHEMATICS 17.2): 3 s power average during voice, gain moves
    // with 0.1 s, at most +-24 dB, applied once 0.5 s of voice has been measured (weight 1 - e^-1/6).
    constexpr double kMatchTauS      = 3.0;
    constexpr double kMatchGainTauS  = 0.1;
    constexpr double kMatchMinWeight = 0.15;
    constexpr double kMatchMinGain   = 0.0630957344480193; // -24 dB
    constexpr double kMatchMaxGain   = 15.848931924611133; // +24 dB
    constexpr double kFastEnvelopeS = 0.005; // common time constant of the fast band envelopes
    constexpr double kSyllableEnvelopeS = 0.015; // nucleus detection: smooths F0 ripple, keeps 2-8 Hz
    constexpr double kLoudnessS = 0.010;         // short-term loudness proxy (DSP_MATHEMATICS 11.2)
    constexpr double kProximityShelfHz = 200.0;
    constexpr double kProximityShelfQ = 0.5;
    constexpr double kLookaheadFadeS = 0.020;
    constexpr double kRoomFadeS = 0.020;      // crossfade of the room reduction and the true-peak stage
    // Smart loudness lifts a phrase only as far as its background stays 15 dB below it.
    constexpr double kPhraseSnrDb = 15.0;

    double slopeFromRatio (double r) noexcept { return 1.0 - 1.0 / std::max (r, 1.0); }
    double ratioFromSlope (double s) noexcept { return 1.0 / (1.0 - std::clamp (s, 0.0, 0.999999)); }
} // namespace

//==================================================================================================
void AvdaProcessor::prepare (double sampleRate, int /*maxBlockSize*/, int numChannels)
{
    fs = (sampleRate > 0.0) ? sampleRate : 48000.0;
    preparedChannels = std::clamp (numChannels, 1, kMaxChannels);

    aParam     = std::exp (-(double) kControlInterval / (kParamTauS * fs));
    aGain      = onePoleCoefficient (kGainTauS, fs);
    bypassStep = 1.0 / (kBypassFadeS * fs);
    aMatchPower = onePoleCoefficient (kMatchTauS, fs);
    aMatchGain  = onePoleCoefficient (kMatchGainTauS, fs);
    aAutoGain  = onePoleCoefficient (10.0, fs);
    aLift      = onePoleCoefficient (0.8, fs);

    eVlfFast.setTimeConstant (kFastEnvelopeS, fs);
    eBodyFast.setTimeConstant (kFastEnvelopeS, fs);
    eSibFast.setTimeConstant (kFastEnvelopeS, fs);
    eHiFast.setTimeConstant (kFastEnvelopeS, fs);
    eVlfSlow.setTimeConstant (0.300, fs);
    eHiSlow.setTimeConstant (0.080, fs);
    eShortTerm.setTimeConstant (0.030, fs);
    eBodySyl.setTimeConstant (kSyllableEnvelopeS, fs);
    eHiSyl.setTimeConstant (kSyllableEnvelopeS, fs);
    eBrightSyl.setTimeConstant (kSyllableEnvelopeS, fs);
    eLoudness.setTimeConstant (kLoudnessS, fs);

    phrase.prepare (fs);
    articulationDetector.prepare (fs);
    sibilanceDetector.prepare (fs);
    plosiveDetector.prepare (fs);
    leveler.prepare (fs);
    peak.prepare (fs);
    analyzer.prepare (fs, kControlInterval);
    syllableEngine.prepare (fs);
    distanceEngine.prepare (fs);
    pitchTracker.prepare (fs);
    formantTracker.prepare (fs);
    breathEngine.prepare (fs);
    roomEngine.prepare (fs, kMaxChannels);
    roomT60.prepare (fs);
    roomLatency = roomEngine.latencySamples();
    roomFadeStep = 1.0 / (kRoomFadeS * fs);
    outputMeter.prepare (fs, std::clamp (numChannels, 1, kMaxChannels));
    truePeakLimiter.prepare (fs, kMaxChannels);
    tpLatency = truePeakLimiter.latencySamples();
    loudnessTarget.prepare (fs);
    tickClock.prepare (fs);
    smartLoudness.prepare (fs);
    noiseGuard.prepare (fs);
    aTake = onePoleCoefficient (0.030, fs);
    takeEar.prepare (fs);
    for (auto& k : takeWeighting)
        k.prepare (fs);
    for (auto& cs : character)
        cs.prepare (fs);

    // Lookahead buffers: the only allocations of the processor, made here and never in process().
    maxLookahead = (int) std::ceil (kMaxLookaheadMs * 1.0e-3 * fs);
    for (auto& s : ch)
    {
        s.dRaw.prepare (maxLookahead);
        s.dIn.prepare (maxLookahead);
        s.dSib.prepare (maxLookahead);
        s.dLo.prepare (maxLookahead);
        s.dTp.prepare (tpLatency + 1);
    }
    holdBroadband.prepare (maxLookahead);
    holdSibilance.prepare (maxLookahead);
    holdPlosive.prepare (maxLookahead);
    holdBreath.prepare (maxLookahead);
    dUsable.prepare (maxLookahead);
    lookaheadFadeStep = 1.0 / (kLookaheadFadeS * fs);
    lookahead = lookaheadFrom = 0;
    lookaheadFade = 1.0;

    cachedAttackMs = cachedReleaseMs = cachedRmsMs = cachedMemTau = cachedPeakAttack = -1.0;
    prepared = true;
    applyTargetsToSmoothers();
    snapSmoothers();
    reset();
    setLookaheadSamples ((int) std::lround (target.lookaheadMs * 1.0e-3 * fs));
    lookaheadFrom = lookahead;
    lookaheadFade = 1.0; // a freshly prepared processor starts at its latency, no fade
    // Likewise the stages that start switched on run from the first sample (their history is the
    // silence before the start), without warm-up or crossfade.
    if (target.truePeak)
    {
        tpState = RoomState::On;
        tpFade = 1.0;
    }
    if (roomLatency > 0 && lookahead >= roomLatency && target.room * target.amount > 1.0e-6)
    {
        roomState = RoomState::On;
        roomFade = 1.0;
    }
}

void AvdaProcessor::setLookaheadSamples (int samples) noexcept
{
    const int d = std::clamp (samples, 0, maxLookahead);
    if (d == lookahead)
        return;
    lookaheadFrom = lookahead;
    lookahead = d;
    lookaheadFade = 0.0;
    holdBroadband.setWindow (d);
    holdSibilance.setWindow (d);
    holdPlosive.setWindow (d);
    holdBreath.setWindow (d);
}

double AvdaProcessor::readDelayed (const DelayLine& line) const noexcept
{
    if (lookaheadFade >= 1.0)
        return line.read (lookahead);
    return line.read (lookaheadFrom) + lookaheadFade * (line.read (lookahead) - line.read (lookaheadFrom));
}

void AvdaProcessor::reset() noexcept
{
    for (auto& s : ch)
    {
        s.vlf.reset(); s.lo.reset(); s.body.reset(); s.sib.reset(); s.hi.reset(); s.sidechainHpf.reset(); s.peakHpf.reset();
        s.kShelfIn.reset(); s.kRlbIn.reset(); s.kShelfOut.reset(); s.kRlbOut.reset();
        s.brightHp1.reset(); s.brightHp2.reset(); s.brightLp.reset();
        s.keyHpf.reset(); s.keyPeakHpf.reset();
        s.kShelfProc.reset(); s.kRlbProc.reset(); s.kShelfDry.reset(); s.kRlbDry.reset();
        s.proximityShelf.setParameters (kProximityShelfHz, kProximityShelfQ, 0.0, fs);
        s.proximityShelf.reset();
        s.dRaw.reset(); s.dIn.reset(); s.dSib.reset(); s.dLo.reset();
        s.sibRoom.reset(); s.loRoom.reset();
        s.dTp.reset();
    }
    updateFilters (true);
    appliedToneDb = 0.0;

    eVlfFast.reset(); eBodyFast.reset(); eSibFast.reset(); eHiFast.reset();
    eVlfSlow.reset(); eHiSlow.reset(); eShortTerm.reset();
    eBodySyl.reset(); eHiSyl.reset(); eBrightSyl.reset(); eLoudness.reset();

    phrase.reset();
    articulationDetector.reset();
    sibilanceDetector.reset();
    plosiveDetector.reset();
    leveler.reset();
    peak.reset();
    syllableEngine.reset();
    distanceEngine.reset(); // keeps a pinned (learned) reference
    pitchTracker.reset();
    formantTracker.reset();
    breathEngine.reset();
    breathIdle = false;
    roomEngine.reset();
    roomT60.reset();
    roomState = RoomState::Off;
    roomFade = 0.0;
    roomWarmup = 0;
    outputMeter.reset();
    truePeakLimiter.reset();
    loudnessTarget.reset();
    tickClock.reset();
    smartLoudness.reset();
    noiseGuard.reset();
    smartWasOn = false;
    guardIdle = true;
    dUsable.reset();
    hostRuns = hostJumped = false;
    takeTrust.restart();
    takeBlend = 0.0;
    playedPower = 0.0;
    playedSamples = 0;
    distanceUsed = distanceStep = deliveryStep = deliveryUsed = 0.0;
    lastGuide = nullptr;
    lastGuideDistance = lastGuideDelivery = takeSwapped = false;
    takeEar.reset();
    for (auto& k : takeWeighting)
        k.reset();
    takeSums = {};
    tpState = RoomState::Off;
    tpFade = 0.0;
    tpWarmup = 0;
    meterResetPending = false;
    holdBroadband.reset();
    holdSibilance.reset();
    holdPlosive.reset();
    holdBreath.reset();
    lookaheadFrom = lookahead;
    lookaheadFade = 1.0;
    for (auto& cs : character)
        cs.reset();

    lift = 0.0;
    density = 0.0;
    lastFreeze = 0.0;
    pendingTick = {};
    tickVlf = tickBody = tickHi = 0.0;
    tickOnset = tickSyllable = false;
    tickSamples = 0;
    leveler.setFreeze (0.0, true);
    prevLevelerPower = 0.0;
    pendingEvent = false;
    prevPeakActive = false;
    sampleCounter = 0;
    eKIn = eKOut = 0.0;
    autoGainDb = 0.0;
    autoGainLin = 1.0;
    autoGainWasOn = target.autoGain;
    gIn = gInTarget;
    gOut = gOutTarget;
    mixNow = mixTarget;
    bypassMix = target.bypass ? 1.0 : 0.0;
    deltaMix = target.delta ? 1.0 : 0.0;
    ePowProc = ePowDry = matchWeight = 0.0;
    matchGain = matchGainTarget = 1.0;
    matchWasOn = target.bypassMatch;
    block = {};
}

//==================================================================================================
void AvdaProcessor::setParameters (const AvdaParameters& p) noexcept
{
    target = p;
    target.mode            = (static_cast<int> (p.mode) < kNumModes) ? p.mode : AvdaMode::Studio;
    target.amount          = clamp01 (p.amount);
    target.thresholdDb     = std::clamp (p.thresholdDb, -80.0, 0.0);
    target.ratio           = std::clamp (p.ratio, 1.0, 50.0);
    target.kneeDb          = std::clamp (p.kneeDb, 0.0, 36.0);
    target.attackMs        = std::clamp (p.attackMs, 0.01, 500.0);
    target.releaseMs       = std::clamp (p.releaseMs, 1.0, 5000.0);
    target.peakCeilingDb   = std::clamp (p.peakCeilingDb, 0.0, 40.0);
    target.articulation    = clamp01 (p.articulation);
    target.sibilance       = clamp01 (p.sibilance);
    target.deEssDb         = std::clamp (p.deEssDb, 0.0, 24.0);
    target.sibilanceFreqHz = std::clamp (p.sibilanceFreqHz, 2000.0, 16000.0);
    target.plosive         = clamp01 (p.plosive);
    target.plosiveCutDb    = std::clamp (p.plosiveCutDb, 0.0, 24.0);
    target.plosiveFreqHz   = std::clamp (p.plosiveFreqHz, 40.0, 400.0);
    target.phraseMemory    = clamp01 (p.phraseMemory);
    target.liftDb          = std::clamp (p.liftDb, 0.0, 18.0);
    target.sidechainHpfHz  = std::clamp (p.sidechainHpfHz, 10.0, 500.0);
    target.inputGainDb     = std::clamp (p.inputGainDb, -48.0, 48.0);
    target.outputGainDb    = std::clamp (p.outputGainDb, -48.0, 48.0);
    target.mix             = clamp01 (p.mix);
    target.drive           = clamp01 (p.drive);
    target.character       = (static_cast<int> (p.character) < static_cast<int> (CharacterType::Count)) ? p.character
                                                                                                         : CharacterType::Off;
    target.syllable              = clamp01 (p.syllable);
    target.syllableTarget        = clamp01 (p.syllableTarget);
    target.syllableMaxBoostDb    = std::clamp (p.syllableMaxBoostDb, 0.0, 18.0);
    target.syllableMaxCutDb      = std::clamp (p.syllableMaxCutDb, 0.0, 18.0);
    target.syllableSpeedMs       = std::clamp (p.syllableSpeedMs, 1.0, 200.0);
    target.syllableSensitivityDb = std::clamp (p.syllableSensitivityDb, 1.0, 20.0);
    target.syllableContext       = std::clamp (p.syllableContext, 3, SyllableLeveler::kMaxContext);
    target.syllableToleranceDb   = std::clamp (p.syllableToleranceDb, 0.0, 12.0);
    target.distance              = clamp01 (p.distance);
    target.distanceMaxGainDb     = std::clamp (p.distanceMaxGainDb, 0.0, 24.0);
    target.distanceResponseS     = std::clamp (p.distanceResponseS, 0.05, 30.0);
    target.distanceGuard         = clamp01 (p.distanceGuard);
    target.proximityRestore      = clamp01 (p.proximityRestore);
    target.lookaheadMs           = std::clamp (p.lookaheadMs, 0.0, kMaxLookaheadMs);
    target.breathDb              = std::clamp (p.breathDb, 0.0, 24.0);
    target.room                  = clamp01 (p.room);
    target.loudnessTarget        = std::clamp (p.loudnessTarget, 0, kNumLoudnessTargets - 1);
    target.truePeak              = p.truePeak;
    target.truePeakCeilingDb     = std::clamp (p.truePeakCeilingDb, -20.0, 0.0);
    target.loudness              = clamp01 (p.loudness);
    target.noiseGuard            = clamp01 (p.noiseGuard);

    syllableConfig.amount           = target.syllable;
    syllableConfig.target           = target.syllableTarget;
    syllableConfig.maxBoostDb       = target.syllableMaxBoostDb;
    syllableConfig.maxCutDb         = target.syllableMaxCutDb;
    syllableConfig.transitionS      = target.syllableSpeedMs * 1.0e-3;
    syllableConfig.sensitivityDb    = target.syllableSensitivityDb;
    syllableConfig.contextSyllables = target.syllableContext;
    syllableConfig.toleranceDb      = target.syllableToleranceDb;
    distanceConfig.amount           = target.distance;
    distanceConfig.maxGainDb        = target.distanceMaxGainDb;
    distanceConfig.responseS        = target.distanceResponseS;
    distanceConfig.guard            = target.distanceGuard;
    distanceConfig.proximity        = target.proximityRestore;
    if (prepared)
        setLookaheadSamples ((int) std::lround (target.lookaheadMs * 1.0e-3 * fs));

    strategyTarget = strategyFor (target.mode);
    applyTargetsToSmoothers();

    gInTarget  = dbToAmplitude (target.inputGainDb);
    gOutTarget = dbToAmplitude (target.outputGainDb);
    mixTarget  = target.mix;

    if (! prepared)
        snapSmoothers();
}

//==================================================================================================
void AvdaProcessor::setTransport (bool running, std::int64_t firstSample) noexcept
{
    // Hosts count the timeline in their own way: up to 2 ms of difference is the same place.
    const auto near = (std::int64_t) (0.002 * fs);
    if (running && (! hostRuns || std::abs (firstSample - hostSample) > near))
    {
        hostSample = firstSample;
        hostJumped = true;
        tickClock.align (firstSample);
    }
    hostRuns = running;
}

void AvdaProcessor::setTakeQueue (TakeQueue* queue) noexcept
{
    if (queue != takeQueue)
    {
        takeQueue = queue;
        takeEar.reset();
        for (auto& k : takeWeighting)
            k.reset();
        takeSums = {};
    }
}

void AvdaProcessor::setTakePlan (const TakePlan* plan) noexcept
{
    if (plan != takePlan)
    {
        takePlan = plan;
        takeTrust.restart();
    }
}

/** Playback starts, or jumps, at a place that was read: the slow measures start from what they were there. */
void AvdaProcessor::startFromTake() noexcept
{
    takeTrust.restart();
    playedPower = 0.0;
    playedSamples = 0;
    takeSums = {};
    const auto tick = takePlan != nullptr ? takePlan->tickOf (hostSample) : 0;
    const bool known = takePlan != nullptr && takePlan->isKnown (tick);
    takeBlend = known ? 1.0 : 0.0;
    if (! known)
        return;
    const auto seed = takePlan->seedAt (tick);
    if (! seed.valid)
        return;
    phrase.seed (seed.floorDb, seed.phraseDb, seed.phraseBodyDb);
    if (seed.syllableKnown)
        syllableEngine.seed (seed.syllableDb, seed.syllableSpreadDb);
    if (seed.voiceKnown)
        distanceEngine.seedSlowLevel (seed.voiceDb);
}

/** READ TAKE: adds up one sample, sends a row at the end of each complete tick. */
void AvdaProcessor::captureTake (const double* before, int numChannels, bool usable, double inputPower, double levelDb, double distanceDb,
                                 const PhraseMemory::Output& pm, bool tick) noexcept
{
    auto& s = takeSums;
    ++s.samples;
    s.usable += usable ? 1 : 0;
    s.inputPower += inputPower;
    if (distanceEngine.measuredVowel())
    {
        ++s.vowel;
        s.level += levelDb;
        s.tilt += distanceEngine.measuredTiltDb();
    }
    takeEar.push (before[0], numChannels > 1 ? before[1] : 0.0);
    for (int c = 0; c < numChannels; ++c)
    {
        const double k = takeWeighting[(std::size_t) c].process (before[c]);
        s.outputPower += k * k;
        s.outputPeak = std::max (s.outputPeak, std::abs (before[c]));
    }
    if (! tick)
        return;
    const int length = tickClock.samplesPerTick();
    if (s.samples == length)
    {
        TakeRow r;
        r.inputTick = TakePlan::floorDiv (hostSample, length);
        r.powerTick = TakePlan::floorDiv (hostSample - lookahead, length);
        r.loudnessTick = TakePlan::floorDiv (hostSample - lookahead - takeEar.delaySamples(), length);
        auto& in = r.in;
        in.inputDb = (float) powerToDb (s.inputPower / length);
        in.share = (float) s.vowel / (float) length;
        if (s.vowel > 0)
        {
            in.levelDb = (float) (s.level / s.vowel);
            in.tiltDb = (float) (s.tilt / s.vowel);
        }
        if (const double f0 = pitchTracker.f0(); pitchTracker.periodicity() >= DistanceCompensator::kMinPeriodicity && f0 >= 55.0 && f0 <= 1000.0)
            in.semitones = (float) (12.0 * std::log2 (f0 / 100.0));
        in.noiseDb = (float) distanceEngine.noiseLevelDb();
        in.distanceDb = (float) distanceDb;
        in.detectorDb = (float) leveler.levelDb();
        in.vowel = (std::int8_t) formantTracker.vowelCell();
        in.usable = 2 * s.usable > length;
        in.floorDb = (float) pm.floorDb;
        in.phraseDb = (float) pm.phraseDb;
        in.phraseBodyDb = (float) pm.phraseBodyDb;
        in.voiceDb = (float) distanceEngine.slowLevelDb();
        in.voiceKnown = distanceEngine.hasSlowLevel();
        in.syllableDb = (float) syllableEngine.typicalLevelDb();
        in.syllableSpreadDb = (float) syllableEngine.spreadDb();
        in.syllableKnown = syllableEngine.knowsSyllables();
        r.out.loudnessDb = (float) takeEar.evaluate();
        r.out.powerDb = (float) powerToDb (s.outputPower / length);
        r.out.peakDb = (float) amplitudeToDb (s.outputPeak);
        takeQueue->push (r);
    }
    s = {};
}

void AvdaProcessor::applyTargetsToSmoothers() noexcept
{
    threshold.target       = target.thresholdDb;
    slope.target           = slopeFromRatio (target.ratio);
    knee.target            = target.kneeDb;
    ceiling.target         = target.peakCeilingDb;
    amount.target          = target.amount;
    articulation.target    = target.articulation;
    sibilance.target       = target.sibilance;
    deEss.target           = target.deEssDb;
    plosive.target         = target.plosive;
    plosiveCut.target      = target.plosiveCutDb;
    phraseMemory.target    = target.phraseMemory;
    liftMax.target         = target.liftDb;
    sibFreqLog2.target     = std::log2 (target.sibilanceFreqHz);
    plosiveFreqLog2.target = std::log2 (target.plosiveFreqHz);
    hpfFreqLog2.target     = std::log2 (target.sidechainHpfHz);
    roomAmount.target      = target.room;

    const auto& s = strategyTarget;
    sPeakSlope.target   = slopeFromRatio (s.peakRatio);
    sPeakKnee.target    = s.peakKneeDb;
    sAllowance.target   = s.articulationAllowanceDb;
    sMaskWeight.target  = s.articulationMaskWeight;
    sRelief.target      = s.reliefAlpha;
    sReliefMax.target   = s.reliefMaxDb;
    sSafety.target      = s.safetyMarginDb;
    sFreeze.target      = s.freezeStrength;
    sDensityBeta.target = s.densityBeta;
    sLiftAlpha.target   = s.liftAlpha;
    sMemoryGate.target  = s.memoryEnabled ? 1.0 : 0.0;

    fetDrive.target         = (target.character == CharacterType::FetInspired) ? target.drive : 0.0;
    transformerDrive.target = (target.character == CharacterType::TransformerInspired) ? target.drive : 0.0;
}

void AvdaProcessor::snapSmoothers() noexcept
{
    for (Smoothed* s : { &threshold, &slope, &knee, &ceiling, &amount, &articulation, &sibilance, &deEss, &plosive,
                         &plosiveCut, &phraseMemory, &liftMax, &sibFreqLog2, &plosiveFreqLog2, &hpfFreqLog2,
                         &sPeakSlope, &sPeakKnee, &sAllowance, &sMaskWeight, &sRelief, &sReliefMax, &sSafety, &sFreeze,
                         &sDensityBeta, &sLiftAlpha, &sMemoryGate, &fetDrive, &transformerDrive, &roomAmount })
        s->snap();
    gIn = gInTarget;
    gOut = gOutTarget;
    mixNow = mixTarget;
}

void AvdaProcessor::updateFilters (bool force) noexcept
{
    const double fSib = std::exp2 (sibFreqLog2.current);
    const double fLo  = std::exp2 (plosiveFreqLog2.current);
    const double fHpf = std::exp2 (hpfFreqLog2.current);

    if (force || std::abs (fSib - appliedSibFreq) > 1.0e-3 * fSib)
    {
        for (auto& s : ch)
        {
            s.sib.setParameters (fSib, kSibQ, fs);
            s.sibRoom.setParameters (fSib, kSibQ, fs);
        }
        appliedSibFreq = fSib;
    }
    if (force || std::abs (fLo - appliedPlosiveFreq) > 1.0e-3 * fLo)
    {
        for (auto& s : ch)
        {
            s.lo.setParameters (fLo, kButterworthQ, fs);
            s.loRoom.setParameters (fLo, kButterworthQ, fs);
        }
        appliedPlosiveFreq = fLo;
    }
    if (force || std::abs (fHpf - appliedHpfFreq) > 1.0e-3 * fHpf)
    {
        for (auto& s : ch)
        {
            s.sidechainHpf.setParameters (fHpf, kButterworthQ, fs);
            s.peakHpf.setParameters (fHpf, kButterworthQ, fs);
            s.keyHpf.setParameters (fHpf, kButterworthQ, fs);
            s.keyPeakHpf.setParameters (fHpf, kButterworthQ, fs);
        }
        appliedHpfFreq = fHpf;
    }
    if (force)
    {
        for (auto& s : ch)
        {
            s.vlf.setParameters (kVlfHz, kButterworthQ, fs);
            s.body.setParameters (kBodyHz, kBodyQ, fs);
            s.hi.setParameters (kHiHz, kButterworthQ, fs);
            s.brightHp1.setParameters (kBrightLowHz, kBrightQ1, fs);
            s.brightHp2.setParameters (kBrightLowHz, kBrightQ2, fs);
            s.brightLp.setParameters (kBrightHighHz, kButterworthQ, fs);
            s.kShelfIn.setParameters (kKShelfHz, kButterworthQ, fs);
            s.kShelfOut.setParameters (kKShelfHz, kButterworthQ, fs);
            s.kRlbIn.setParameters (kRlbHz, kRlbQ, fs);
            s.kRlbOut.setParameters (kRlbHz, kRlbQ, fs);
            s.kShelfProc.setParameters (kKShelfHz, kButterworthQ, fs);
            s.kShelfDry.setParameters (kKShelfHz, kButterworthQ, fs);
            s.kRlbProc.setParameters (kRlbHz, kRlbQ, fs);
            s.kRlbDry.setParameters (kRlbHz, kRlbQ, fs);
        }
    }
}

void AvdaProcessor::controlTick() noexcept
{
    for (Smoothed* s : { &threshold, &slope, &knee, &ceiling, &amount, &articulation, &sibilance, &deEss, &plosive,
                         &plosiveCut, &phraseMemory, &liftMax, &sibFreqLog2, &plosiveFreqLog2, &hpfFreqLog2,
                         &sPeakSlope, &sPeakKnee, &sAllowance, &sMaskWeight, &sRelief, &sReliefMax, &sSafety, &sFreeze,
                         &sDensityBeta, &sLiftAlpha, &sMemoryGate, &fetDrive, &transformerDrive, &roomAmount })
        s->step (aParam);
    roomEngine.setAmount (roomAmount.current * amount.current);
    roomEngine.setT60 (roomT60.t60Seconds());
    truePeakLimiter.setCeilingDb (target.truePeakCeilingDb);

    updateFilters (false);

    const auto& s = strategyTarget;
    if (target.attackMs != cachedAttackMs || target.releaseMs != cachedReleaseMs || s.levelerRmsMs != cachedRmsMs
        || s.memoryTauS != cachedMemTau)
    {
        leveler.setTimeConstants (target.attackMs * 1.0e-3, target.releaseMs * 1.0e-3, s.memoryTauS, s.levelerRmsMs * 1.0e-3);
        cachedAttackMs = target.attackMs;
        cachedReleaseMs = target.releaseMs;
        cachedRmsMs = s.levelerRmsMs;
        cachedMemTau = s.memoryTauS;
    }
    if (s.peakAttackMs != cachedPeakAttack)
    {
        peak.setAttack (s.peakAttackMs * 1.0e-3);
        cachedPeakAttack = s.peakAttackMs;
    }
    aPeakRelease = onePoleCoefficient (s.peakReleaseMs * 1.0e-3 * (1.0 + sDensityBeta.current * density), fs);
    leveler.setFreeze (lastFreeze);

    // Proximity restoration shelf follows the distance gain at control rate (0 dB = identity).
    const double toneDb = (frozenGrDb >= 0.0) ? 0.0 : amount.current * clamp01 (distanceConfig.proximity) * distanceUsed;
    if (std::abs (toneDb - appliedToneDb) > 0.01 || (toneDb == 0.0 && appliedToneDb != 0.0))
    {
        for (auto& c : ch)
            c.proximityShelf.setParameters (kProximityShelfHz, kProximityShelfQ, toneDb, fs);
        appliedToneDb = toneDb;
    }

    if (tickSamples > 0)
    {
        const double inv = 1.0 / tickSamples;
        pendingTick.vlfPower = tickVlf * inv;
        pendingTick.bodyPower = tickBody * inv;
        pendingTick.hiPower = tickHi * inv;
        pendingTick.articulationOnset = tickOnset;
        pendingTick.syllableFinished = tickSyllable;
        pendingTick.syllableSpreadDb = syllableEngine.spreadDb();
        pendingTick.distanceDeficitDb = distanceEngine.deficitDb();
        pendingTick.distanceEffort = distanceEngine.effort();
        analyzer.update (pendingTick);
        tickVlf = tickBody = tickHi = 0.0;
        tickOnset = tickSyllable = false;
        tickSamples = 0;
    }

    if (target.autoGain && eKIn > 1.0e-10 && eKOut > 1.0e-10)
    {
        autoGainDb = std::clamp (10.0 * std::log10 (eKIn / eKOut), 0.0, 24.0);
        autoGainLin = dbToAmplitude (autoGainDb);
    }
}

//==================================================================================================
void AvdaProcessor::process (float* const* channels, int numChannels, int numSamples, float* telemetry,
                             const float* const* sidechain, int numSidechainChannels) noexcept
{
    const int C = std::min (numChannels, kMaxChannels);
    if (numSamples <= 0 || C <= 0)
        return;
    // External side-chain (v0.4): only with a key and only when asked for; otherwise the detectors
    // keep following the input.
    const int K = (sidechain != nullptr && target.externalSidechain) ? std::min (numSidechainChannels, kMaxChannels) : 0;
    const bool matchOn = target.bypassMatch;
    if (matchOn && ! matchWasOn)
    {
        for (auto& s : ch)
        {
            s.kShelfProc.reset(); s.kRlbProc.reset(); s.kShelfDry.reset(); s.kRlbDry.reset();
        }
        ePowProc = ePowDry = matchWeight = 0.0;
    }
    matchWasOn = matchOn;
    const double deltaTarget = target.delta ? 1.0 : 0.0;

    ScopedFlushDenormals noDenormals;
    if (meterResetPending)
    {
        outputMeter.reset();
        meterResetPending = false;
    }

    block = {};
    double sumInSq = 0.0, sumOutSq = 0.0, liftSum = 0.0;
    double syllableMin = 1.0e30, syllableMax = -1.0e30;
    int syllablesFinished = 0;
    const double invC = 1.0 / C;
    const bool autoGainOn = target.autoGain;
    if (autoGainOn && ! autoGainWasOn)
    {
        for (auto& s : ch)
        {
            s.kShelfOut.reset(); s.kRlbOut.reset();
        }
        eKIn = eKOut = 0.0;
        autoGainDb = 0.0;
        autoGainLin = 1.0;
    }
    autoGainWasOn = autoGainOn;
    const double bypassTarget = target.bypass ? 1.0 : 0.0;
    // Smart loudness follows the global Amount like every dynamic action (0 % = off).
    const double smartDepth = frozenGrDb >= 0.0 ? 0.0 : target.loudness * target.amount;
    const bool smartOn = smartDepth > 0.0;

    // A plan that says nothing about the gains in use leaves them alone.
    const TakePlan* const guide = hostRuns ? takePlan : nullptr;
    const bool guideDistance = guide != nullptr && guide->hasDistance && target.distance > 0.0;
    const bool guideDelivery = guide != nullptr && guide->hasDelivery && (smartOn || target.loudnessTarget > 0);
    if (hostJumped)
    {
        startFromTake();
        if (smartWasOn)
            smartLoudness.jump();
        hostJumped = takeSwapped = false;
        distanceStep = deliveryStep = 0.0;
    }
    else if (guide != lastGuide || guideDistance != lastGuideDistance || guideDelivery != lastGuideDelivery)
    {
        takeSwapped = true;
        takeBlend = guide != nullptr && guide->isKnown (guide->tickOf (hostSample)) && takeTrust.isTrusted() ? 1.0 : 0.0;
    }
    lastGuide = guide;
    lastGuideDistance = guideDistance;
    lastGuideDelivery = guideDelivery;

    for (int n = 0; n < numSamples; ++n)
    {
        if (sampleCounter % kControlInterval == 0)
            controlTick();
        ++sampleCounter;

        gIn    = gInTarget + aGain * (gIn - gInTarget);
        gOut   = gOutTarget + aGain * (gOut - gOutTarget);
        mixNow = mixTarget + aGain * (mixNow - mixTarget);
        if (bypassMix < bypassTarget)
            bypassMix = std::min (bypassTarget, bypassMix + bypassStep);
        else if (bypassMix > bypassTarget)
            bypassMix = std::max (bypassTarget, bypassMix - bypassStep);
        if (deltaMix < deltaTarget)
            deltaMix = std::min (deltaTarget, deltaMix + bypassStep);
        else if (deltaMix > deltaTarget)
            deltaMix = std::max (deltaTarget, deltaMix - bypassStep);

        //-- 1. band analysis ------------------------------------------------------------------
        // The analysis runs on the undelayed input: with lookahead the sidechain leads the audio
        // path by the latency. Removal components are built as complements of the opposite band
        // (DSP_MATHEMATICS 3.4):
        //   dLo = x - HP_fp(x) = lp + k bp   ("everything below f_p")
        //   dHi = x - LP_3k(x) = hp + k bp   ("everything above 3 kHz")
        // so that x - m d = (1 - m) x + m HP(x) never exceeds unity gain. Subtracting a fraction of
        // the low-pass output itself (x - m LP(x)) boosts the region above the cutoff, where the
        // low-pass output is phase-inverted (found by measurement: +1.8 dB at the cutoff for m = 1).
        double u[kMaxChannels] {}, x[kMaxChannels] {}, dLo[kMaxChannels] {}, sib[kMaxChannels] {}, dHi[kMaxChannels] {};
        double pX = 0.0, pVlf = 0.0, pBody = 0.0, pSib = 0.0, pHi = 0.0, pBright = 0.0, pK = 0.0, xMono = 0.0;
        for (int c = 0; c < C; ++c)
        {
            auto& s = ch[(std::size_t) c];
            u[c] = sanitise ((double) channels[c][n]);
            x[c] = u[c] * gIn;
            const double vlf  = s.vlf.process (x[c]).lp;
            dLo[c]            = x[c] - s.lo.process (x[c]).hp;
            const double body = s.body.process (x[c]).bpNormalised;
            sib[c]            = s.sib.process (x[c]).bpNormalised;
            const auto hiOut  = s.hi.process (x[c]);
            dHi[c]            = x[c] - hiOut.lp;
            const double bright = s.brightLp.process (s.brightHp2.process (s.brightHp1.process (x[c]).hp).hp).lp;
            // K-weighting approximation: loudness proxy of the syllable and distance engines and
            // input measurement of the auto gain.
            const double kx = s.kRlbIn.process (x[c] + (kKShelfGain - 1.0) * s.kShelfIn.process (x[c]).hp).hp;
            pX += x[c] * x[c];
            pVlf += vlf * vlf;
            pBody += body * body;
            pSib += sib[c] * sib[c];
            pHi += hiOut.hp * hiOut.hp;
            pBright += bright * bright;
            pK += kx * kx;
            xMono += x[c];
        }
        pX *= invC; pVlf *= invC; pBody *= invC; pSib *= invC; pHi *= invC; pBright *= invC; pK *= invC;
        pitchTracker.push (xMono * invC, sampleCounter - 1);
        formantTracker.push (xMono * invC, sampleCounter - 1);
        roomT60.push (xMono * invC); // the room is estimated on the original signal

        const double lVlfF = powerToDb (eVlfFast.process (pVlf));
        const double lVlfS = powerToDb (eVlfSlow.process (pVlf));
        const double lBody = powerToDb (eBodyFast.process (pBody));
        const double lSib  = powerToDb (eSibFast.process (pSib));
        const double lHiF  = powerToDb (eHiFast.process (pHi));
        const double lHiS  = powerToDb (eHiSlow.process (pHi));
        const double lSt   = powerToDb (eShortTerm.process (pX));
        const double lBodySyl = powerToDb (eBodySyl.process (pBody));
        const double lHiSyl   = powerToDb (eHiSyl.process (pHi));
        const double lBright  = powerToDb (eBrightSyl.process (pBright));
        const double lLoud    = powerToDb (eLoudness.process (pK));

        //-- 2. phrase memory and event detectors ---------------------------------------------
        // The phrase level integrates the previous sample's sidechain power (one-sample lag)
        // to break the floor -> detectors -> masks -> sidechain dependency within a sample.
        const auto pm = phrase.process (lSt, prevLevelerPower, pBody, pendingEvent);
        density = pm.density;

        const double cA = articulationDetector.process (lHiF, lHiS, lBody, pm.floorDb, phrase.onsetRate());
        const double cS = sibilanceDetector.process (lSib, lBody, pm.floorDb, pm.phraseBodyDb, pm.established, deEss.current);
        const double cP = plosiveDetector.process (lVlfF, lVlfS, lBody, pm.floorDb, plosiveCut.current);

        //-- 2b. H syllable-synchronous gain, I distance compensation ------------------------
        // Both are gains composed in dB before the leveler (DSP_MATHEMATICS 11, 12): the leveler,
        // the peak engine and the safety limiter see the signal as these engines have shaped it.
        // Voicing proxy: the body band dominates the high band (not a fricative or a whisper) and is
        // not dwarfed by the very-low band (not a pop: a pop leaks into the body band, but its
        // energy sits below 100 Hz). The second test is lenient (S(.; -10, -4)) so that low voices
        // with a strong fundamental still count as voiced.
        const double voiced = smoothstep (lBodySyl - lHiSyl, -3.0, 3.0) * smoothstep (lBodySyl - lVlfF, -10.0, -4.0);
        const double gSyl = syllableEngine.process ({ lBodySyl, lLoud, voiced, pm.floorDb, pm.active, pm.lowLevel, cP },
                                                    syllableConfig);
        // The distance cues need clean vowels: a fricative over a vowel would read as a brighter voice.
        const double clearlyVoiced = smoothstep (lBodySyl - lHiSyl, 3.0, 9.0) * smoothstep (lBodySyl - lVlfF, -10.0, -4.0);
        distanceEngine.process ({ pm.active, pm.lowLevel, clearlyVoiced, cP, pK, lLoud, lBright, lBodySyl, lSt, pm.floorDb,
                                  syllableEngine.inNucleus(), formantTracker.vowelCell(), pitchTracker.f0(),
                                  pitchTracker.periodicity() },
                                distanceConfig);
        double gDist = distanceEngine.gainDb();
        const bool tick = tickClock.step(); // last sample of a 10 ms tick
        // READ TAKE (v0.5, DSP_MATHEMATICS 19): where the audio is the one that was read, its gains are known.
        double gDistAudio = gDist;
        if (guide != nullptr || takeBlend > 0.0)
        {
            playedPower += pK;
            ++playedSamples;
            const auto place = guide != nullptr ? guide->tickOf (hostSample) : 0;
            const bool known = guide != nullptr && guide->isKnown (place);
            if (tick)
            {
                if (known && playedSamples == tickClock.samplesPerTick())
                    takeTrust.update (powerToDb (playedPower / playedSamples), guide->inputLevelDb (place));
                playedPower = 0.0;
                playedSamples = 0;
            }
            const double wanted = known && takeTrust.isTrusted() ? 1.0 : 0.0;
            takeBlend = wanted + aTake * (takeBlend - wanted);
            if (std::abs (takeBlend - wanted) < 1.0e-6)
                takeBlend = wanted;
            if (guideDistance && takeBlend > 0.0)
            {
                gDistAudio += takeBlend * (guide->at (guide->distanceDb, hostSample - lookahead) - gDist);
                gDist += takeBlend * (guide->at (guide->distanceDb, hostSample) - gDist);
            }
        }
        if (takeSwapped)
            distanceStep = distanceUsed - gDistAudio;
        if (distanceStep != 0.0)
        {
            gDistAudio += distanceStep;
            gDist += distanceStep;
            distanceStep = std::abs (distanceStep) < 1.0e-4 ? 0.0 : aTake * distanceStep;
        }
        distanceUsed = gDistAudio;
        const double gPre = (frozenGrDb >= 0.0) ? 0.0 : gSyl + gDist;

        //-- 2c. breath control (DSP_MATHEMATICS 14): an attenuation applied after the leveler,
        // which holds its gain in low-level passages anyway.
        // Off and released: nothing to compute (v0.4.1); the engine starts afresh when Breath is turned up.
        double breathDemandDb = 0.0;
        if (target.breathDb > 0.0 || breathEngine.demandDb() != 0.0)
        {
            if (breathIdle)
            {
                breathEngine.reset();
                breathIdle = false;
            }
            breathDemandDb = breathEngine.process ({ distanceEngine.hasSlowLevel(), lSt, distanceEngine.slowLevelDb(), pm.floorDb,
                                                     pitchTracker.periodicity(), lBody, lHiF, cP },
                                                   target.breathDb);
        }
        else
        {
            breathIdle = true;
        }
        const double gPrePower = dbToPower (gPre);
        if (syllableEngine.syllableFinished())
            ++syllablesFinished;

        //-- 3. composite sidechains ----------------------------------------------------------
        const double mP = plosive.current * cP;
        const double mS = sibilance.current * cS;
        const double mH = std::min (1.0, std::max (mS, sMaskWeight.current * articulation.current * cA));

        // Split-band cuts are known at this point; the safety limiter is referred to the signal
        // that will actually be output (after the de-ess and plosive cuts), so a pop already
        // removed by the dynamic low-shelf does not also trigger broadband limiting. The audio
        // path is delayed by the lookahead, so it receives hold-averaged cuts that are in place
        // when the event arrives (identity without lookahead).
        const double a = amount.current;
        double sibCutDb = sibilanceDetector.cutDemandDb(), loCutDb = plosiveDetector.cutDemandDb();
        if (frozenGrDb >= 0.0)
            sibCutDb = loCutDb = 0.0;
        const double sibCutAudioDb = holdSibilance.process (sibCutDb);
        const double loCutAudioDb  = holdPlosive.process (loCutDb);
        const double cutSibNow = 1.0 - dbToAmplitude (-a * sibCutDb);
        const double cutLoNow  = 1.0 - dbToAmplitude (-a * loCutDb);
        const double cutSib    = 1.0 - dbToAmplitude (-a * sibCutAudioDb);
        const double cutLo     = 1.0 - dbToAmplitude (-a * loCutAudioDb);

        double pLev = 0.0, peakMasked = 0.0, peakFull = 0.0;
        for (int c = 0; c < C; ++c)
        {
            const double sLev = ch[(std::size_t) c].sidechainHpf.process (x[c] - mP * dLo[c] - mH * dHi[c]).hp;
            pLev += sLev * sLev;
            // The peak detector is high-passed like the leveler's: energy below the sidechain HPF
            // belongs to plosive management, not to broadband peak control.
            const double sPk = ch[(std::size_t) c].peakHpf.process (x[c] - mP * dLo[c] - mS * dHi[c]).hp;
            peakMasked = std::max (peakMasked, std::abs (sPk));
            // De-ess: bell cut (|H| <= 1). Plosive: crossfade towards HP_fp(x), a low shelf with
            // DC gain 1 - cutLo and no bump.
            peakFull = std::max (peakFull, std::abs (x[c] - cutSibNow * sib[c] - cutLoNow * dLo[c]));
        }
        pLev *= invC;
        // External key (v0.4, DSP_MATHEMATICS 17.3): the leveler and the peak detector follow the
        // side-chain input at its own level, through the same high-pass, without the voice's event
        // masks and pre-gains. The safety limiter keeps the voice's own peak: it protects the output.
        double keyPre = gPre, keyPrePower = gPrePower;
        if (K > 0)
        {
            double pKey = 0.0, peakKey = 0.0;
            for (int c = 0; c < C; ++c)
            {
                const double k = sanitise ((double) sidechain[std::min (c, K - 1)][n]);
                const double kl = ch[(std::size_t) c].keyHpf.process (k).hp;
                pKey += kl * kl;
                peakKey = std::max (peakKey, std::abs (ch[(std::size_t) c].keyPeakHpf.process (k).hp));
            }
            pLev = pKey * invC;
            peakMasked = peakKey;
            keyPre = 0.0;
            keyPrePower = 1.0;
        }

        //-- 4. leveler, relief, peak engine --------------------------------------------------
        const double T = threshold.current;
        // Freeze reaches the mode's full strength at 50 % Phrase Memory; applied at control rate.
        lastFreeze = sFreeze.current * std::min (1.0, 2.0 * phraseMemory.current) * std::max (pm.active ? 0.0 : 1.0, pm.lowLevel);
        const double grRaw = leveler.process (pLev * keyPrePower, { T, ratioFromSlope (slope.current), knee.current,
                                                                    sMemoryGate.current * phraseMemory.current });
        const double relief = sRelief.current * articulation.current * cA * std::min (grRaw, sReliefMax.current);
        const double grLev = grRaw - relief;

        const double peakThreshold = T + ceiling.current + sAllowance.current * articulation.current * cA;
        const double grPk = peak.process (amplitudeToDb (peakMasked) + keyPre - grLev, peakThreshold,
                                          ratioFromSlope (sPeakSlope.current), sPeakKnee.current,
                                          amplitudeToDb (peakFull) + gPre - grLev, T + ceiling.current + sSafety.current,
                                          aPeakRelease);

        //-- 5. lift ---------------------------------------------------------------------------
        // Lift fills only the deficit that distance compensation left, and the two upward gains
        // share one SNR guard.
        const double uMax = liftMax.current;
        if (uMax > 1.0e-6 && pm.established)
        {
            if (pm.active && pm.lowLevel < 0.5)
            {
                const double snrRoom = std::max (0.0, pm.phraseDb - pm.floorDb - kLiftSnrDb - gDist);
                const double demand = std::clamp (sLiftAlpha.current * (T - (pm.phraseDb + gDist)), 0.0, std::min (uMax, snrRoom));
                lift = demand + aLift * (lift - demand);
            }
            lift = std::min (lift, uMax);
        }
        else
        {
            lift *= aLift;
        }

        //-- 6. coordination -------------------------------------------------------------------
        double grBroadband = softBudget (grLev + grPk, kBudgetDb, kBudgetKneeDb);
        double grAudio = holdBroadband.process (grBroadband);
        const double breathAudioDb = holdBreath.process (frozenGrDb >= 0.0 ? 0.0 : breathDemandDb);
        double liftNow = lift;
        const double gPreAudio = (gDistAudio == gDist || frozenGrDb >= 0.0) ? gPre : gSyl + gDistAudio;
        double gainDb = a * (gPreAudio + liftNow - grAudio - breathAudioDb);
        if (frozenGrDb >= 0.0)
        {
            grBroadband = grAudio = frozenGrDb;
            liftNow = 0.0;
            gainDb = -frozenGrDb;
        }
        const double gBroadband = dbToAmplitude (gainDb);
        const double makeup = autoGainOn ? autoGainLin : 1.0;

        //-- 7. audio path (delayed by the lookahead), mix, output, bypass ----------------------
        const bool delayed = lookahead > 0 || lookaheadFade < 1.0;
        double kOut = 0.0;
        for (int c = 0; c < C; ++c)
        {
            auto& s = ch[(std::size_t) c];
            s.dRaw.push (u[c]);
            s.dIn.push (x[c]);
            s.dSib.push (sib[c]);
            s.dLo.push (dLo[c]);
        }

        // 7a. Room reduction (DSP_MATHEMATICS 15): the STFT stage reads the input L samples earlier
        // than the audio path (L = its latency), so its output is aligned with the lookahead; the
        // split-band cuts are then rebuilt from the room-reduced signal. Engages after a warm-up and
        // crossfades in and out over 20 ms; while it is off the path is exactly the plain one.
        const bool roomWanted = roomLatency > 0 && lookahead >= roomLatency && lookaheadFade >= 1.0
                                && frozenGrDb < 0.0 && roomAmount.current * a > 1.0e-6;
        if (roomState == RoomState::Off && roomWanted)
        {
            roomEngine.reset();
            for (auto& s : ch)
            {
                s.sibRoom.reset();
                s.loRoom.reset();
            }
            roomState = RoomState::Warming;
            roomWarmup = 2 * roomLatency;
        }
        double yRoom[kMaxChannels] {}, wPre[kMaxChannels] {}, wOut[kMaxChannels] {}, uSrc[kMaxChannels] {};
        if (roomState != RoomState::Off)
        {
            double frame[kMaxChannels] {};
            for (int c = 0; c < C; ++c)
                frame[c] = ch[(std::size_t) c].dIn.read (lookahead - roomLatency);
            roomEngine.process (frame, C);
            for (int c = 0; c < C; ++c)
            {
                auto& s = ch[(std::size_t) c];
                const double sibR = s.sibRoom.process (frame[c]).bpNormalised;
                const double loR = frame[c] - s.loRoom.process (frame[c]).hp;
                yRoom[c] = frame[c] - cutSib * sibR - cutLo * loR;
            }
            if (roomState == RoomState::Warming)
            {
                if (! roomWanted)
                    roomState = RoomState::Off;
                else if (--roomWarmup <= 0)
                    roomState = RoomState::On;
            }
            else if (roomWanted)
            {
                roomFade = std::min (1.0, roomFade + roomFadeStep);
            }
            else
            {
                roomFade = std::max (0.0, roomFade - roomFadeStep);
                if (roomFade <= 0.0)
                    roomState = RoomState::Off;
            }
        }

        for (int c = 0; c < C; ++c)
        {
            auto& s = ch[(std::size_t) c];
            double uA = u[c], xA = x[c], sibA = sib[c], loA = dLo[c];
            if (delayed)
            {
                uA = readDelayed (s.dRaw);
                xA = readDelayed (s.dIn);
                sibA = readDelayed (s.dSib);
                loA = readDelayed (s.dLo);
            }
            double yCut = xA - cutSib * sibA - cutLo * loA;
            if (roomFade > 0.0)
                yCut += roomFade * (yRoom[c] - yCut);
            // Proximity restoration shelf: exact identity at 0 dB.
            const double yPre = s.proximityShelf.process (yCut);
            double y = gBroadband * yPre;
            if (autoGainOn)
            {
                const double ky = s.kRlbOut.process (y + (kKShelfGain - 1.0) * s.kShelfOut.process (y).hp).hp;
                kOut += ky * ky;
            }
            y *= makeup;
            // Optional circuit-inspired colouration (exact identity while both drives are 0).
            y = character[(std::size_t) c].process (y, fetDrive.current, transformerDrive.current, a * grAudio);
            const double w = mixNow * y + (1.0 - mixNow) * xA;
            wOut[c] = w;
            wPre[c] = gOut * w;
            uSrc[c] = uA;
        }

        //-- 7b. delivery (DSP_MATHEMATICS 16): loudness target gain, true-peak ceiling, bypass, meter.
        // The target gain aims at the BS.1770 loudness (sliding gated window) of the signal before
        // it and holds in pauses and breaths.
        const double targetLufs = target.loudnessTarget > 0 ? kLoudnessTargetLufs[target.loudnessTarget]
                                                            : std::numeric_limits<double>::quiet_NaN();
        double targetGainDb = 0.0, guardDb = 0.0;
        // What smart loudness may judge: active voice, no pop, no breath. A soft phrase after a loud one is "low level" for
        // its first half second, like a breath; unlike a breath it has a pitch.
        const bool usable = pm.active && cP < 0.5 && (pm.lowLevel < 0.5 || pitchTracker.periodicity() >= DistanceCompensator::kMinPeriodicity);
        if (takeQueue != nullptr && hostRuns)
            captureTake (wOut, C, usable, pK, lLoud, gDist, pm, tick);
        if (! smartOn)
        {
            if (smartWasOn)
                loudnessTarget.start (smartLoudness.gainDb()); // goes on from there
            targetGainDb = loudnessTarget.process (wPre, C, targetLufs, pm.active && pm.lowLevel < 0.5);
        }
        else
        {
            // Smart loudness (v0.5, DSP_MATHEMATICS 18): one gain for the phrases and the target.
            if (! smartWasOn)
            {
                const double now = loudnessTarget.gainDbValue();
                const bool remembered = now == 0.0 && std::isfinite (knownDelivery) && knownDeliveryTarget == target.loudnessTarget;
                smartLoudness.start (remembered ? knownDelivery : now, remembered || now != 0.0);
                dUsable.reset();
            }
            dUsable.push (usable ? 1.0 : 0.0);
            const double room = distanceEngine.hasSlowLevel()
                                    ? distanceEngine.slowLevelDb() + NoiseGuard::kPowerAboveMeanDb - distanceEngine.noiseLevelDb() - kPhraseSnrDb
                                    : 0.0;
            targetGainDb = smartLoudness.process ({ wOut, C, targetLufs, target.outputGainDb, dUsable.read (lookahead) > 0.5, room,
                                                    tpFade * truePeakLimiter.gainReductionDb(), tick },
                                                  smartDepth);
        }
        smartWasOn = smartOn;
        if (guideDelivery && takeBlend > 0.0)
        {
            targetGainDb += takeBlend * (guide->at (guide->deliveryDb, hostSample - lookahead) - targetGainDb);
            if (smartOn)
                smartLoudness.follow (targetGainDb);
            else
                loudnessTarget.follow (targetGainDb);
        }
        if (takeSwapped)
        {
            deliveryStep = deliveryUsed - targetGainDb;
            takeSwapped = false;
        }
        if (deliveryStep != 0.0)
        {
            targetGainDb += deliveryStep;
            deliveryStep = std::abs (deliveryStep) < 1.0e-4 ? 0.0 : aTake * deliveryStep;
        }
        deliveryUsed = targetGainDb;
        ++hostSample;
        // Noise guard (DSP_MATHEMATICS 18.5): where nobody speaks, the gain added so far is taken back.
        if (smartOn || ! guardIdle)
        {
            if (guardIdle)
                noiseGuard.reset();
            const double added = gainDb + (autoGainOn ? autoGainDb : 0.0) + targetGainDb;
            guardDb = noiseGuard.process ({ lLoud, distanceEngine.hasSlowLevel(), distanceEngine.slowLevelDb(), syllableEngine.inNucleus(), added },
                                          smartOn ? target.noiseGuard : 0.0);
            guardIdle = ! smartOn && guardDb == 0.0;
        }
        const double gTarget = (targetGainDb == 0.0 && guardDb == 0.0) ? 1.0 : dbToAmplitude (targetGainDb - guardDb);

        // True-peak limiter: adds its latency; engages after a warm-up and crossfades in and out
        // over 20 ms (like the room stage); the bypass signal is delayed alike.
        if (tpState == RoomState::Off && target.truePeak)
        {
            truePeakLimiter.reset();
            for (auto& s : ch)
                s.dTp.reset();
            tpState = RoomState::Warming;
            tpWarmup = tpLatency + 1;
        }
        double limited[kMaxChannels] {}, finalFrame[kMaxChannels] {};
        for (int c = 0; c < C; ++c)
            limited[c] = wPre[c] * gTarget;
        if (tpState != RoomState::Off)
            truePeakLimiter.process (limited, C);
        double yProc[kMaxChannels] {}, yDry[kMaxChannels] {};
        for (int c = 0; c < C; ++c)
        {
            auto& s = ch[(std::size_t) c];
            double y = wPre[c] * gTarget, uOut = uSrc[c];
            if (tpState != RoomState::Off)
            {
                s.dTp.push (uSrc[c]);
                y += tpFade * (limited[c] - y);
                uOut += tpFade * (s.dTp.read (tpLatency) - uOut);
            }
            yProc[c] = y;
            yDry[c] = uOut;
        }
        // Closed loop around the true-peak limiter (DSP_MATHEMATICS 16.4): the loudness it takes
        // away is measured and given back to the target gain.
        if (target.loudnessTarget > 0 && tpState != RoomState::Off && ! smartOn)
        {
            double gained[kMaxChannels] {};
            for (int c = 0; c < C; ++c)
                gained[c] = wPre[c] * gTarget;
            loudnessTarget.observeLimiter (gained, yProc, C);
        }
        else
        {
            loudnessTarget.resetLoop();
        }

        // 7c. Monitoring (v0.4, DSP_MATHEMATICS 17): Match measures the K-weighted loudness of the
        // processed and of the bypass signal during voice (3 s) and scales the bypass signal to the
        // processed loudness; Delta outputs the processed signal minus the (matched) bypass signal.
        // Both are exact identities while off.
        if (matchOn)
        {
            double kp = 0.0, kd = 0.0;
            for (int c = 0; c < C; ++c)
            {
                auto& s = ch[(std::size_t) c];
                const double yp = s.kRlbProc.process (yProc[c] + (kKShelfGain - 1.0) * s.kShelfProc.process (yProc[c]).hp).hp;
                const double yd = s.kRlbDry.process (yDry[c] + (kKShelfGain - 1.0) * s.kShelfDry.process (yDry[c]).hp).hp;
                kp += yp * yp;
                kd += yd * yd;
            }
            if (pm.active && pm.lowLevel < 0.5)
            {
                ePowProc = aMatchPower * ePowProc + (1.0 - aMatchPower) * kp * invC;
                ePowDry  = aMatchPower * ePowDry  + (1.0 - aMatchPower) * kd * invC;
                matchWeight = aMatchPower * matchWeight + (1.0 - aMatchPower);
            }
            if (matchWeight > kMatchMinWeight && ePowDry > 1.0e-12 && ePowProc > 1.0e-12)
                matchGainTarget = std::clamp (std::sqrt (ePowProc / ePowDry), kMatchMinGain, kMatchMaxGain);
        }
        else
        {
            matchGainTarget = 1.0;
        }
        matchGain = matchGainTarget + aMatchGain * (matchGain - matchGainTarget);
        if (std::abs (matchGain - matchGainTarget) < 1.0e-9)
            matchGain = matchGainTarget;

        for (int c = 0; c < C; ++c)
        {
            const double bypassSignal = yDry[c] * matchGain;
            double out = yProc[c];
            if (deltaMix > 0.0)
                out -= deltaMix * bypassSignal;
            if (bypassMix >= 1.0)
                out = bypassSignal;
            else if (bypassMix > 0.0)
                out += bypassMix * (bypassSignal - out);
            channels[c][n] = (float) out;
            finalFrame[c] = out;

            block.inputPeak[c]  = std::max (block.inputPeak[c], (float) std::abs (u[c]));
            block.outputPeak[c] = std::max (block.outputPeak[c], (float) std::abs (out));
            sumInSq += u[c] * u[c];
            sumOutSq += out * out;
        }
        if (tpState == RoomState::Warming)
        {
            if (! target.truePeak)
                tpState = RoomState::Off;
            else if (--tpWarmup <= 0)
                tpState = RoomState::On;
        }
        else if (tpState == RoomState::On)
        {
            if (target.truePeak)
                tpFade = std::min (1.0, tpFade + roomFadeStep);
            else if ((tpFade = std::max (0.0, tpFade - roomFadeStep)) <= 0.0)
                tpState = RoomState::Off;
        }
        block.truePeakGrMax = std::max (block.truePeakGrMax, (float) (tpFade * truePeakLimiter.gainReductionDb()));
        outputMeter.push (finalFrame, C);
        if (lookaheadFade < 1.0)
            lookaheadFade = std::min (1.0, lookaheadFade + lookaheadFadeStep);
        if (autoGainOn && pm.active)
        {
            kOut *= invC;
            eKIn = pK + aAutoGain * (eKIn - pK);
            eKOut = kOut + aAutoGain * (eKOut - kOut);
        }

        //-- 8. events and telemetry ------------------------------------------------------------
        const bool peakActive = peak.isDemandActive();
        pendingEvent = articulationDetector.onsetEvent() || (peakActive && ! prevPeakActive);
        prevPeakActive = peakActive;
        prevLevelerPower = pLev;

        // Statistics for the automatic adaptation (consumed at control rate).
        tickVlf += pVlf;
        tickBody += pBody;
        tickHi += pHi;
        tickOnset = tickOnset || articulationDetector.onsetEvent();
        tickSyllable = tickSyllable || syllableEngine.syllableFinished();
        ++tickSamples;
        pendingTick.active = pm.active && pm.lowLevel < 0.5;
        pendingTick.levelerDb = leveler.levelDb();
        pendingTick.phraseDb = pm.phraseDb;
        pendingTick.phraseBodyDb = pm.phraseBodyDb;
        pendingTick.floorDb = pm.floorDb;
        pendingTick.confSibilance = cS;
        pendingTick.confPlosive = cP;
        pendingTick.sibilanceDb = lSib;

        const double totalGainDb = gainDb + (autoGainOn ? autoGainDb : 0.0);
        if (telemetry != nullptr)
        {
            float* r = telemetry + (std::size_t) n * kTelNumColumns;
            r[kTelGrLeveler]        = (float) grLev;
            r[kTelGrPeak]           = (float) grPk;
            r[kTelGrBroadband]      = (float) grAudio;
            r[kTelLift]             = (float) liftNow;
            r[kTelGrSibilance]      = (float) sibCutAudioDb;
            r[kTelGrPlosive]        = (float) loCutAudioDb;
            r[kTelConfArticulation] = (float) cA;
            r[kTelConfSibilance]    = (float) cS;
            r[kTelConfPlosive]      = (float) cP;
            r[kTelActivity]         = pm.active ? 1.0f : 0.0f;
            r[kTelLowLevel]         = (float) pm.lowLevel;
            r[kTelLevelerLevel]     = (float) leveler.levelDb();
            r[kTelFloor]            = (float) pm.floorDb;
            r[kTelPhraseLevel]      = (float) pm.phraseDb;
            r[kTelTotalGain]        = (float) totalGainDb;
            r[kTelDensity]          = (float) pm.density;
            r[kTelSyllableGain]     = (float) gSyl;
            r[kTelNucleus]          = syllableEngine.inNucleus() ? 1.0f : 0.0f;
            r[kTelDistanceGain]     = (float) gDist;
            r[kTelDistanceEffort]   = (float) distanceEngine.effort();
            r[kTelDistanceDeficit]  = (float) distanceEngine.deficitDb();
            r[kTelDistanceTiltDrop] = (float) (distanceEngine.tiltReferenceDb() - distanceEngine.tiltDb());
            r[kTelDistanceTilt]     = (float) distanceEngine.tiltDb();
            r[kTelF0]               = (float) pitchTracker.f0();
            r[kTelPeriodicity]      = (float) pitchTracker.periodicity();
            const double pitchRef = distanceEngine.pitchReferenceSemitones();
            r[kTelDistancePitchDrop] = std::isfinite (pitchRef) ? (float) (pitchRef - distanceEngine.pitchSemitones()) : 0.0f;
            r[kTelDistanceMelodySlope] = (float) distanceEngine.melodySlope();
            r[kTelBreath]           = (float) breathEngine.confidence();
            r[kTelRoomSuppression]  = (float) (roomFade * roomEngine.meanSuppressionDb());
            r[kTelRoomT60]          = (float) roomT60.t60Seconds();
            r[kTelTargetGain]       = (float) targetGainDb;
            r[kTelTruePeakGr]       = (float) (tpFade * truePeakLimiter.gainReductionDb());
            const double momentary = outputMeter.momentaryLufs(); // NaN until the first 400 ms
            r[kTelMomentary]        = std::isfinite (momentary) ? (float) momentary : -120.0f;
            r[kTelGrBreath]         = (float) (frozenGrDb >= 0.0 ? 0.0 : a * breathAudioDb);
            r[kTelPhraseGain]       = (float) (smartOn ? targetGainDb - smartLoudness.restDb() : 0.0);
            r[kTelNoiseGuard]       = (float) guardDb;
        }

        block.grLevelerMax        = std::max (block.grLevelerMax, (float) grLev);
        block.grPeakMax           = std::max (block.grPeakMax, (float) grPk);
        block.grBroadbandMax      = std::max (block.grBroadbandMax, (float) grAudio);
        block.grSibilanceMax      = std::max (block.grSibilanceMax, (float) (a * sibCutAudioDb));
        block.grPlosiveMax        = std::max (block.grPlosiveMax, (float) (a * loCutAudioDb));
        block.grBreathMax         = std::max (block.grBreathMax, (float) (a * breathAudioDb));
        block.confArticulationMax = std::max (block.confArticulationMax, (float) cA);
        block.confSibilanceMax    = std::max (block.confSibilanceMax, (float) cS);
        block.confPlosiveMax      = std::max (block.confPlosiveMax, (float) cP);
        block.noiseGuardDb        = std::max (block.noiseGuardDb, (float) guardDb);
        liftSum += liftNow;
        syllableMin = std::min (syllableMin, gSyl);
        syllableMax = std::max (syllableMax, gSyl);
        block.totalGainDb   = (float) totalGainDb;
        block.floorDb       = (float) pm.floorDb;
        block.phraseLevelDb = (float) pm.phraseDb;
        block.active        = pm.active;
    }

    const double denom = (double) numSamples * C;
    block.inputRmsDb  = (float) powerToDb (sumInSq / denom);
    block.outputRmsDb = (float) powerToDb (sumOutSq / denom);
    block.liftMean    = (float) (liftSum / numSamples);
    block.autoGainDb  = (float) (autoGainOn ? autoGainDb : 0.0);
    block.syllableGainDb    = (float) syllableEngine.gainDb();
    block.syllableGainMinDb = (float) syllableMin;
    block.syllableGainMaxDb = (float) syllableMax;
    block.syllablesFinished = syllablesFinished;
    block.nucleus           = syllableEngine.inNucleus();
    block.distanceGainDb    = (float) distanceEngine.gainDb();
    block.distanceEffort    = (float) distanceEngine.effort();
    block.distanceDeficitDb = (float) distanceEngine.deficitDb();
    block.distancePinned    = distanceEngine.isPinned();
    block.breathConfidence  = (float) breathEngine.confidence();
    block.roomSuppressionDb = (float) (roomFade * roomEngine.meanSuppressionDb());
    block.roomT60           = (float) roomT60.t60Seconds();
    block.roomT60Confidence = (float) roomT60.confidence();
    block.roomActive        = roomFade > 0.0;
    block.roomAvailable     = roomLatency > 0 && lookahead >= roomLatency;
    block.momentaryLufs     = (float) outputMeter.momentaryLufs();
    block.shortTermLufs     = (float) outputMeter.shortTermLufs();
    block.integratedLufs    = (float) outputMeter.integratedLufs();
    block.loudnessRangeLu   = (float) outputMeter.loudnessRangeLu();
    block.truePeakMaxDbtp   = (float) outputMeter.truePeakMaxDbtp();
    block.targetGainDb      = (float) (smartOn ? smartLoudness.gainDb() : loudnessTarget.gainDbValue());
    block.truePeakActive    = tpFade > 0.0;
    block.matchGainDb       = (float) amplitudeToDb (matchGain);
    block.sidechainActive   = K > 0;
    block.phraseGainDb      = (float) (smartOn ? smartLoudness.gainDb() - smartLoudness.restDb() : 0.0);
    block.smartKnowsVoice   = smartOn && smartLoudness.knowsVoice();
    block.takeInUse         = takeBlend > 0.5;
    block.deliveryRestDb    = smartOn && smartLoudness.knowsRest() ? (float) smartLoudness.restDb() : std::numeric_limits<float>::quiet_NaN();
}

} // namespace zygote::dsp


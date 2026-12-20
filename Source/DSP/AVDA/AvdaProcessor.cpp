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
    constexpr double kFastEnvelopeS = 0.005; // common time constant of the fast band envelopes

    double slopeFromRatio (double r) noexcept { return 1.0 - 1.0 / std::max (r, 1.0); }
    double ratioFromSlope (double s) noexcept { return 1.0 / (1.0 - std::clamp (s, 0.0, 0.999999)); }
} // namespace

//==================================================================================================
void AvdaProcessor::prepare (double sampleRate, int /*maxBlockSize*/, int numChannels) noexcept
{
    fs = (sampleRate > 0.0) ? sampleRate : 48000.0;
    preparedChannels = std::clamp (numChannels, 1, kMaxChannels);

    aParam     = std::exp (-(double) kControlInterval / (kParamTauS * fs));
    aGain      = onePoleCoefficient (kGainTauS, fs);
    bypassStep = 1.0 / (kBypassFadeS * fs);
    aAutoGain  = onePoleCoefficient (10.0, fs);
    aLift      = onePoleCoefficient (0.8, fs);

    eVlfFast.setTimeConstant (kFastEnvelopeS, fs);
    eBodyFast.setTimeConstant (kFastEnvelopeS, fs);
    eSibFast.setTimeConstant (kFastEnvelopeS, fs);
    eHiFast.setTimeConstant (kFastEnvelopeS, fs);
    eVlfSlow.setTimeConstant (0.300, fs);
    eHiSlow.setTimeConstant (0.080, fs);
    eShortTerm.setTimeConstant (0.030, fs);

    phrase.prepare (fs);
    articulationDetector.prepare (fs);
    sibilanceDetector.prepare (fs);
    plosiveDetector.prepare (fs);
    leveler.prepare (fs);
    peak.prepare (fs);
    analyzer.prepare (fs, kControlInterval);
    for (auto& cs : character)
        cs.prepare (fs);

    cachedAttackMs = cachedReleaseMs = cachedRmsMs = cachedMemTau = cachedPeakAttack = -1.0;
    prepared = true;
    applyTargetsToSmoothers();
    snapSmoothers();
    reset();
}

void AvdaProcessor::reset() noexcept
{
    for (auto& s : ch)
    {
        s.vlf.reset(); s.lo.reset(); s.body.reset(); s.sib.reset(); s.hi.reset(); s.sidechainHpf.reset(); s.peakHpf.reset();
        s.kShelfIn.reset(); s.kRlbIn.reset(); s.kShelfOut.reset(); s.kRlbOut.reset();
    }
    updateFilters (true);

    eVlfFast.reset(); eBodyFast.reset(); eSibFast.reset(); eHiFast.reset();
    eVlfSlow.reset(); eHiSlow.reset(); eShortTerm.reset();

    phrase.reset();
    articulationDetector.reset();
    sibilanceDetector.reset();
    plosiveDetector.reset();
    leveler.reset();
    peak.reset();
    for (auto& cs : character)
        cs.reset();

    lift = 0.0;
    density = 0.0;
    lastFreeze = 0.0;
    pendingTick = {};
    tickVlf = tickBody = tickHi = 0.0;
    tickOnset = false;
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

    strategyTarget = strategyFor (target.mode);
    applyTargetsToSmoothers();

    gInTarget  = dbToAmplitude (target.inputGainDb);
    gOutTarget = dbToAmplitude (target.outputGainDb);
    mixTarget  = target.mix;

    if (! prepared)
        snapSmoothers();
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
                         &sDensityBeta, &sLiftAlpha, &sMemoryGate, &fetDrive, &transformerDrive })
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
            s.sib.setParameters (fSib, kSibQ, fs);
        appliedSibFreq = fSib;
    }
    if (force || std::abs (fLo - appliedPlosiveFreq) > 1.0e-3 * fLo)
    {
        for (auto& s : ch)
            s.lo.setParameters (fLo, kButterworthQ, fs);
        appliedPlosiveFreq = fLo;
    }
    if (force || std::abs (fHpf - appliedHpfFreq) > 1.0e-3 * fHpf)
    {
        for (auto& s : ch)
        {
            s.sidechainHpf.setParameters (fHpf, kButterworthQ, fs);
            s.peakHpf.setParameters (fHpf, kButterworthQ, fs);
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
            s.kShelfIn.setParameters (kKShelfHz, kButterworthQ, fs);
            s.kShelfOut.setParameters (kKShelfHz, kButterworthQ, fs);
            s.kRlbIn.setParameters (kRlbHz, kRlbQ, fs);
            s.kRlbOut.setParameters (kRlbHz, kRlbQ, fs);
        }
    }
}

void AvdaProcessor::controlTick() noexcept
{
    for (Smoothed* s : { &threshold, &slope, &knee, &ceiling, &amount, &articulation, &sibilance, &deEss, &plosive,
                         &plosiveCut, &phraseMemory, &liftMax, &sibFreqLog2, &plosiveFreqLog2, &hpfFreqLog2,
                         &sPeakSlope, &sPeakKnee, &sAllowance, &sMaskWeight, &sRelief, &sReliefMax, &sSafety, &sFreeze,
                         &sDensityBeta, &sLiftAlpha, &sMemoryGate, &fetDrive, &transformerDrive })
        s->step (aParam);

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

    if (tickSamples > 0)
    {
        const double inv = 1.0 / tickSamples;
        pendingTick.vlfPower = tickVlf * inv;
        pendingTick.bodyPower = tickBody * inv;
        pendingTick.hiPower = tickHi * inv;
        pendingTick.articulationOnset = tickOnset;
        analyzer.update (pendingTick);
        tickVlf = tickBody = tickHi = 0.0;
        tickOnset = false;
        tickSamples = 0;
    }

    if (target.autoGain && eKIn > 1.0e-10 && eKOut > 1.0e-10)
    {
        autoGainDb = std::clamp (10.0 * std::log10 (eKIn / eKOut), 0.0, 24.0);
        autoGainLin = dbToAmplitude (autoGainDb);
    }
}

//==================================================================================================
void AvdaProcessor::process (float* const* channels, int numChannels, int numSamples, float* telemetry) noexcept
{
    const int C = std::min (numChannels, kMaxChannels);
    if (numSamples <= 0 || C <= 0)
        return;

    ScopedFlushDenormals noDenormals;

    block = {};
    double sumInSq = 0.0, sumOutSq = 0.0, liftSum = 0.0;
    const double invC = 1.0 / C;
    const bool autoGainOn = target.autoGain;
    if (autoGainOn && ! autoGainWasOn)
    {
        for (auto& s : ch)
        {
            s.kShelfIn.reset(); s.kRlbIn.reset(); s.kShelfOut.reset(); s.kRlbOut.reset();
        }
        eKIn = eKOut = 0.0;
        autoGainDb = 0.0;
        autoGainLin = 1.0;
    }
    autoGainWasOn = autoGainOn;
    const double bypassTarget = target.bypass ? 1.0 : 0.0;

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

        //-- 1. band analysis -----------------------------------------------------------------
        // Removal components are built as complements of the opposite band (DSP_MATHEMATICS 3.4):
        //   dLo = x - HP_fp(x) = lp + k bp   ("everything below f_p")
        //   dHi = x - LP_3k(x) = hp + k bp   ("everything above 3 kHz")
        // so that x - m d = (1 - m) x + m HP(x) never exceeds unity gain. Subtracting a fraction of
        // the low-pass output itself (x - m LP(x)) boosts the region above the cutoff, where the
        // low-pass output is phase-inverted (found by measurement: +1.8 dB at the cutoff for m = 1).
        double u[kMaxChannels] {}, x[kMaxChannels] {}, dLo[kMaxChannels] {}, sib[kMaxChannels] {}, dHi[kMaxChannels] {};
        double pX = 0.0, pVlf = 0.0, pBody = 0.0, pSib = 0.0, pHi = 0.0;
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
            pX += x[c] * x[c];
            pVlf += vlf * vlf;
            pBody += body * body;
            pSib += sib[c] * sib[c];
            pHi += hiOut.hp * hiOut.hp;
        }
        pX *= invC; pVlf *= invC; pBody *= invC; pSib *= invC; pHi *= invC;

        const double lVlfF = powerToDb (eVlfFast.process (pVlf));
        const double lVlfS = powerToDb (eVlfSlow.process (pVlf));
        const double lBody = powerToDb (eBodyFast.process (pBody));
        const double lSib  = powerToDb (eSibFast.process (pSib));
        const double lHiF  = powerToDb (eHiFast.process (pHi));
        const double lHiS  = powerToDb (eHiSlow.process (pHi));
        const double lSt   = powerToDb (eShortTerm.process (pX));

        //-- 2. phrase memory and event detectors ---------------------------------------------
        // The phrase level integrates the previous sample's sidechain power (one-sample lag)
        // to break the floor -> detectors -> masks -> sidechain dependency within a sample.
        const auto pm = phrase.process (lSt, prevLevelerPower, pBody, pendingEvent);
        density = pm.density;

        const double cA = articulationDetector.process (lHiF, lHiS, lBody, pm.floorDb, phrase.onsetRate());
        const double cS = sibilanceDetector.process (lSib, lBody, pm.floorDb, pm.phraseBodyDb, pm.established, deEss.current);
        const double cP = plosiveDetector.process (lVlfF, lVlfS, lBody, pm.floorDb, plosiveCut.current);

        //-- 3. composite sidechains ----------------------------------------------------------
        const double mP = plosive.current * cP;
        const double mS = sibilance.current * cS;
        const double mH = std::min (1.0, std::max (mS, sMaskWeight.current * articulation.current * cA));

        // Split-band cuts are known at this point; the safety limiter is referred to the signal
        // that will actually be output (after the de-ess and plosive cuts), so a pop already
        // removed by the dynamic low-shelf does not also trigger broadband limiting.
        const double a = amount.current;
        double sibCutDb = sibilanceDetector.cutDemandDb(), loCutDb = plosiveDetector.cutDemandDb();
        if (frozenGrDb >= 0.0)
            sibCutDb = loCutDb = 0.0;
        const double cutSib = 1.0 - dbToAmplitude (-a * sibCutDb);
        const double cutLo  = 1.0 - dbToAmplitude (-a * loCutDb);

        double pLev = 0.0, peakMasked = 0.0, peakFull = 0.0;
        double yPre[kMaxChannels] {};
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
            yPre[c] = x[c] - cutSib * sib[c] - cutLo * dLo[c];
            peakFull = std::max (peakFull, std::abs (yPre[c]));
        }
        pLev *= invC;

        //-- 4. leveler, relief, peak engine --------------------------------------------------
        const double T = threshold.current;
        // Freeze reaches the mode's full strength at 50 % Phrase Memory; applied at control rate.
        lastFreeze = sFreeze.current * std::min (1.0, 2.0 * phraseMemory.current) * std::max (pm.active ? 0.0 : 1.0, pm.lowLevel);
        const double grRaw = leveler.process (pLev, { T, ratioFromSlope (slope.current), knee.current,
                                                      sMemoryGate.current * phraseMemory.current });
        const double relief = sRelief.current * articulation.current * cA * std::min (grRaw, sReliefMax.current);
        const double grLev = grRaw - relief;

        const double peakThreshold = T + ceiling.current + sAllowance.current * articulation.current * cA;
        const double grPk = peak.process (amplitudeToDb (peakMasked) - grLev, peakThreshold,
                                          ratioFromSlope (sPeakSlope.current), sPeakKnee.current,
                                          amplitudeToDb (peakFull) - grLev, T + ceiling.current + sSafety.current,
                                          aPeakRelease);

        //-- 5. lift ---------------------------------------------------------------------------
        const double uMax = liftMax.current;
        if (uMax > 1.0e-6 && pm.established)
        {
            if (pm.active && pm.lowLevel < 0.5)
            {
                const double snrRoom = std::max (0.0, pm.phraseDb - pm.floorDb - kLiftSnrDb);
                const double demand = std::clamp (sLiftAlpha.current * (T - pm.phraseDb), 0.0, std::min (uMax, snrRoom));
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
        double liftNow = lift;
        double gainDb = a * (liftNow - grBroadband);
        if (frozenGrDb >= 0.0)
        {
            grBroadband = frozenGrDb;
            liftNow = 0.0;
            gainDb = -frozenGrDb;
        }
        const double gBroadband = dbToAmplitude (gainDb);
        const double makeup = autoGainOn ? autoGainLin : 1.0;

        //-- 7. audio path, mix, output, bypass -------------------------------------------------
        double kIn = 0.0, kOut = 0.0;
        for (int c = 0; c < C; ++c)
        {
            auto& s = ch[(std::size_t) c];
            double y = gBroadband * yPre[c];
            if (autoGainOn)
            {
                const double kx = s.kRlbIn.process (x[c] + (kKShelfGain - 1.0) * s.kShelfIn.process (x[c]).hp).hp;
                const double ky = s.kRlbOut.process (y + (kKShelfGain - 1.0) * s.kShelfOut.process (y).hp).hp;
                kIn += kx * kx;
                kOut += ky * ky;
            }
            y *= makeup;
            // Optional circuit-inspired colouration (exact identity while both drives are 0).
            y = character[(std::size_t) c].process (y, fetDrive.current, transformerDrive.current, a * grBroadband);
            const double w = mixNow * y + (1.0 - mixNow) * x[c];
            double out = gOut * w;
            if (bypassMix >= 1.0)
                out = u[c];
            else if (bypassMix > 0.0)
                out += bypassMix * (u[c] - out);
            channels[c][n] = (float) out;

            block.inputPeak[c]  = std::max (block.inputPeak[c], (float) std::abs (u[c]));
            block.outputPeak[c] = std::max (block.outputPeak[c], (float) std::abs (out));
            sumInSq += u[c] * u[c];
            sumOutSq += out * out;
        }
        if (autoGainOn && pm.active)
        {
            kIn *= invC;
            kOut *= invC;
            eKIn = kIn + aAutoGain * (eKIn - kIn);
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
            r[kTelGrBroadband]      = (float) grBroadband;
            r[kTelLift]             = (float) liftNow;
            r[kTelGrSibilance]      = (float) sibCutDb;
            r[kTelGrPlosive]        = (float) loCutDb;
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
        }

        block.grLevelerMax        = std::max (block.grLevelerMax, (float) grLev);
        block.grPeakMax           = std::max (block.grPeakMax, (float) grPk);
        block.grBroadbandMax      = std::max (block.grBroadbandMax, (float) grBroadband);
        block.grSibilanceMax      = std::max (block.grSibilanceMax, (float) (a * sibCutDb));
        block.grPlosiveMax        = std::max (block.grPlosiveMax, (float) (a * loCutDb));
        block.confArticulationMax = std::max (block.confArticulationMax, (float) cA);
        block.confSibilanceMax    = std::max (block.confSibilanceMax, (float) cS);
        block.confPlosiveMax      = std::max (block.confPlosiveMax, (float) cP);
        liftSum += liftNow;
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
}

} // namespace zygote::dsp


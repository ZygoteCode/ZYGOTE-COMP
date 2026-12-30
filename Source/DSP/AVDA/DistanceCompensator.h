#pragma once

#include "DSP/Core/MinStatistics.h"
#include "DSP/Core/OnePole.h"
#include "DSP/Spectral/FormantTracker.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>

namespace zygote::dsp
{
/** I — Distance Compensation, docs/DSP_MATHEMATICS.md section 12.

    Restores the level a voice has close to the microphone when the talker moves away, while
    leaving deliberate changes of vocal effort largely alone. Every cue is measured on active,
    voiced sound only (whispers, consonants and pops freeze the estimate) and relative to the
    talker's own close reference, never as an absolute threshold. Breaths are excluded by the
    phrase-memory low-level state, except when "low-level" voiced sound lasts more than 0.6 s
    (leaky count): that is a softer or farther passage, not a breath (breaths last 0.2-0.6 s).
    The same constants serve speech and singing, in every mode (v0.3.1).

    Cues, all averaged in dB over vowel nuclei with a cumulative-average start:
      level   L_m  K-weighted level, 0.5 s: drives the gain.
      slow    L_s  the same, 1 s: the level matched in time with T.
      melody  P    F0 in semitones (YIN tracker), averaged like L_m and L_s. The level of a singing
                   voice follows its melody (median of 20 VocalSet singers: 0.73 dB per semitone in
                   scales, 0.78 in arpeggios, 0.75 in songs). The slope g is learnt near the
                   reference (ridge regression, prior 0.8 dB/st), and the level expected at the
                   present pitch, L_ref + g (P - P_ref), replaces L_ref in every deficit: a low,
                   softer note is no longer a distant voice. (v0.2.1 read a lower pitch as lower
                   effort in speech; on real voices that cue brought false evidence, from singing
                   and intonation, and no better protection once the level follows the pitch.)
      tilt    T    L(3-8 kHz) - L_K, the band first cleaned of its own noise (power subtraction, at
                   most -15 dB), 1 s. Falls when the voice is softer (about 0.7 dB per dB on real
                   singers), stays put or rises when only the distance grows. Up to v0.3.0 it was a
                   second-order 3 kHz high-pass against the 600 Hz band: the body of a dark vowel
                   leaked through the high-pass and hid a third of the change.
      depth   M    peak-to-valley range of the vocalic envelope (250 ms trackers, 1 s smoothing):
                   secondary room cue that can only reduce the effort evidence.

    Vowel normalisation (section 12.8): each nucleus frame is labelled with a vowel cell (formant
    tracker, F1 x F2) and its tilt is compared with the talker's own typical tilt for that vowel:
    T_n = T - o_c, o_c = average of (T - X) over the cell's frames, X = the raw tilt average over
    all nuclei (tau 4 s). X and o_c learn only near the reference (weight u): a vowel first heard in
    a softer or farther passage stays unknown instead of swallowing the change into its offset.

    References (L_m,ref, L_s,ref, P_ref, T_ref, M_ref) are matched typical values, tracked together
    by one symmetric average (tau 4 s, 0.3 s at the start):
        deficits   D_m = L_m,ref + g (P_m - P_m,ref) - L_m (gain),  D_s likewise (1 s),
                   D_f from the 150 ms power level (sees a fresh drop at once),
                   D_T = T_ref - T,  D_M = M_ref - M
        evidence   e = S(D_T / (k_e max(D_s, 3)); 0.3, 0.8) S(D_s; 1, 3) (1 - S(D_M; 2, 6)),
                   k_e = 0.4 dB/dB: full above 0.32 dB of tilt per dB of level, none below 0.12
                   eps = e smoothed 0.2 s (gain),  A = S(e smoothed 2 s; 0.5, 0.9) (references)
        weight     u = 1 - S(max(D_f, D_m, D_s); 3, 5) (1 - guard A), rate x (1 + 2 guard A):
                   near or above the reference the references follow the voice; below it only as far
                   as *sustained* evidence explains the deficit by effort. (v0.3.0 used the fast
                   evidence: one darker note could move the reference down by 12 dB in 3 s, for good,
                   and the distant voice was then left alone.)
        target     G* = amount w D_m S(D_m; 3, 8), w = 1 - min(1, 1.5 guard eps), clamped to
                   [0, maxGain] and to the noise margin
                   min(min(L_m, L_fast) - N - 12, L_m,ref - N - 25)
                   (deficits below ~5 dB are left to the leveler: there the cues are too small to
                   tell effort from distance)
        noise      N = min(phrase floor, minimum over the last 8 s of non-periodic frames): in
                   legato singing without a pause for 8 s the phrase floor climbs to the voice
                   itself, and the margin used to switch the gain off. The noise of the tilt's band
                   is measured on the same non-periodic frames, + 1 dB (the minimum of its 15 ms
                   envelope over 8 s lies that far below the mean); measured on every frame, a take
                   that starts on the voice read 15 dB too dark until the first pause.
        gain       G  rises with the response time, falls four times faster, holds in pauses
        tone       LF shelf = proximity * G
    "Learn" pins the references. Constants chosen on one half of the speakers of three real-voice
    corpora (VocalSet, vocadito, PTDB-TUG) and checked on the other half: section 12.9 and the M12
    report. Deterministic, bounded, no allocation. */
class DistanceCompensator
{
public:
    struct Config
    {
        double amount = 0.0;
        double maxGainDb = 12.0;
        double responseS = 1.0;
        double guard = 0.75;
        double proximity = 0.0;
    };

    struct Inputs
    {
        bool active;
        double lowLevel;
        double voiced;         // 0..1, clear voicing (body band >= HF band + 6 dB)
        double plosive;        // 0..1; pops freeze every cue
        double loudnessPower;  // K-weighted power (linear)
        double loudnessDb;     // K-weighted level, dB (10 ms envelope)
        double brightDb;       // level of the 3-8 kHz band, dB (15 ms envelope)
        double vocalicDb;
        double shortTermDb;    // unweighted level, dB (30 ms envelope), for the noise floor
        double floorDb;        // phrase-memory noise floor, dB
        bool nucleus;          // inside a vocalic nucleus (syllable engine's detector)
        int vowelCell;         // FormantTracker cell, -1 when unknown
        double f0Hz;           // YIN estimate (held between analyses)
        double periodicity;    // 0..1
    };

    static constexpr double kTiltSlope = 0.4;          // k_e, dB of tilt per dB of level (effort)
    static constexpr double kProtection = 1.5;         // full protection from eps = 1 / (1.5 guard)
    static constexpr double kVoiceAboveFloorDb = 12.0;
    static constexpr double kLiftedFloorBelowRefDb = 25.0;
    static constexpr double kWarmupS = 0.5;
    static constexpr double kRefTauS = 4.0;
    static constexpr double kHoldLowDb = 3.0, kHoldHighDb = 5.0;  // deficits that stop the references
    static constexpr double kMediumTauS = 0.5;
    static constexpr double kSlowTauS = 1.0;
    static constexpr double kSlowWarmupS = 0.25;
    static constexpr double kRawTauS = 4.0;            // raw nucleus tilt average X used by the vowel offsets
    static constexpr double kCellTauS = 2.0;           // vowel offset average, in that vowel's own nucleus time
    static constexpr double kCellWarmupS = 0.2;
    static constexpr double kEvidenceTauS = 0.2;
    static constexpr double kAcceptTauS = 2.0;         // evidence sustained this long moves the references
    static constexpr double kAcceptBoost = 2.0;        // reference rate x (1 + 2 guard A)
    static constexpr double kMelodyTauS = 10.0;        // level/pitch regression, in nucleus time
    static constexpr double kMelodyPriorSlope = 0.8;   // dB per semitone
    static constexpr double kMelodyPriorWeight = 5.0;  // semitones^2
    static constexpr double kMelodyMaxSlope = 1.5;
    static constexpr double kMelodyMaxInterval = 12.0; // semitones
    static constexpr double kNoisePeriodicity = 0.5;   // less periodic frames may be noise
    static constexpr double kNoiseBiasDb = 1.0;        // mean minus 8 s minimum of the band's noise envelope
    static constexpr double kChargeS = 0.1;            // the envelopes charge from silence: no noise yet
    static constexpr double kMinPeriodicity = 0.7;     // more periodic frames have a pitch
    static constexpr double kLowRunS = 0.6;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        dt = 1.0 / fs;
        aLevelFast = onePoleCoefficient (0.150, fs);
        aTracker = onePoleCoefficient (0.250, fs);
        aDepth = onePoleCoefficient (1.0, fs);
        aRef = onePoleCoefficient (kRefTauS, fs);
        aEvidence = onePoleCoefficient (kEvidenceTauS, fs);
        aAccept = onePoleCoefficient (kAcceptTauS, fs);
        aMedium = onePoleCoefficient (kMediumTauS, fs);
        aSlow = onePoleCoefficient (kSlowTauS, fs);
        aRaw = onePoleCoefficient (kRawTauS, fs);
        aCell = onePoleCoefficient (kCellTauS, fs);
        aMelody = onePoleCoefficient (kMelodyTauS, fs);
        brightFloor.prepare (fs);
        noiseFloor.prepare (fs);
        cachedResponse = -1.0;
        reset();
    }

    void reset() noexcept
    {
        eLevelFast = 0.0;
        levelMed = levelSlow = tilt = 0.0;
        mediumSeconds = slowSeconds = 0.0;
        pitchMed = pitchSlow = pitchSeconds = 0.0;
        cachedF0 = cachedSemitones = 0.0;
        meanPitch = meanLevel = varPitch = covPitchLevel = melodySeconds = 0.0;
        lowRun = 0.0;
        rawTilt = rawSeconds = 0.0;
        cells = {};
        learnWeight = 1.0;
        brightFloor.reset();
        noiseFloor.reset();
        peakTrack = valleyTrack = depth = 0.0;
        trackersStarted = false;
        activeSeconds = 0.0;
        refSeconds = 0.0;
        elapsed = 0.0;
        if (! pinned)
        {
            levelMedRef = levelSlowRef = depthRef = pitchMedRef = pitchSlowRef = 0.0;
            refsValid = pitchRefValid = false;
        }
        if (! tiltPinned)
        {
            tiltRef = 0.0;
            tiltRefValid = false;
        }
        gain = 0.0;
        effortValue = acceptValue = 0.0;
        deficitValue = 0.0;
    }

    /** Pins the references to the cues measured now (the talker is close). */
    bool learnReference() noexcept
    {
        if (activeSeconds < kWarmupS || slowSeconds < kSlowWarmupS)
            return false;
        levelMedRef = levelMed;
        levelSlowRef = levelSlow;
        tiltRef = tilt;
        depthRef = depth;
        pitchRefValid = pitchSeconds >= kSlowWarmupS;
        pitchMedRef = pitchMed;
        pitchSlowRef = pitchSlow;
        refsValid = tiltRefValid = tiltPinned = pinned = true;
        return true;
    }

    /** Restores pinned references (from a saved session). A NaN pitch means "no pitch reference". A
        NaN tilt means that the session predates the present tilt measure (v0.3.1): the tilt
        reference is then tracked automatically, near the pinned level. */
    void setPinnedReferences (double levelMedDb, double levelSlowDb, double tiltDb, double depthDb, double pitchSt) noexcept
    {
        levelMedRef = levelMedDb;
        levelSlowRef = levelSlowDb;
        tiltRefValid = tiltPinned = std::isfinite (tiltDb);
        tiltRef = tiltPinned ? tiltDb : 0.0;
        depthRef = depthDb;
        pitchRefValid = std::isfinite (pitchSt);
        pitchMedRef = pitchSlowRef = pitchRefValid ? pitchSt : 0.0;
        refsValid = pinned = true;
    }

    /** Level of the voice (slow average over its vowels) known beforehand from a take that was read: the breath
        engine has its reference before the first vowel. */
    void seedSlowLevel (double levelDb) noexcept
    {
        if (slowSeconds == 0.0)
        {
            levelSlow = levelDb;
            tilt = 0.0;
            slowSeconds = kSlowWarmupS;
        }
    }

    /** Returns to automatic reference tracking. */
    void unpin() noexcept { pinned = tiltPinned = false; }

    void process (const Inputs& in, const Config& cfg) noexcept
    {
        if (cfg.responseS != cachedResponse)
        {
            cachedResponse = cfg.responseS;
            const double tau = std::clamp (cfg.responseS, 0.05, 30.0);
            aRise = onePoleCoefficient (tau, fs);
            aFall = onePoleCoefficient (std::max (0.05, 0.25 * tau), fs);
        }

        measuredNow = false;
        // Noise floors. A sustained voice is periodic, room noise is not: frames with a clear period are
        // left out, so each 8 s window spans the last 8 s of consonants and pauses.
        elapsed += dt;
        if (in.periodicity < kNoisePeriodicity && elapsed >= kChargeS)
        {
            brightFloor.process (in.brightDb);
            noiseFloor.process (in.shortTermDb);
        }
        const double brightNoise = brightFloor.value() + kNoiseBiasDb;
        const double noiseDb = std::min (in.floorDb, noiseFloor.value (in.floorDb));
        noiseValue = noiseDb;

        const bool voicedSound = in.active && in.voiced > 0.5 && in.plosive < 0.5;
        if (voicedSound && in.lowLevel >= 0.5)
            lowRun = std::min (1.0, lowRun + dt);
        else
            lowRun = std::max (0.0, lowRun - 0.25 * dt);
        const bool voice = voicedSound && (in.lowLevel < 0.5 || lowRun >= kLowRunS);
        if (! voice)
            return; // pauses, breaths, consonants: every state holds

        activeSeconds += dt;
        eLevelFast = in.loudnessPower + aLevelFast * (eLevelFast - in.loudnessPower);

        if (! trackersStarted)
        {
            peakTrack = valleyTrack = in.vocalicDb;
            trackersStarted = true;
        }
        peakTrack = std::max (in.vocalicDb, in.vocalicDb + aTracker * (peakTrack - in.vocalicDb));
        valleyTrack = std::min (in.vocalicDb, in.vocalicDb + aTracker * (valleyTrack - in.vocalicDb));
        const double range = peakTrack - valleyTrack;
        depth = range + aDepth * (depth - range);

        // Matched measures inside vowel nuclei: onsets, decays and room tails of a softer voice have
        // their high band near the noise floor and read brighter than the vowel.
        if (in.nucleus)
        {
            if (in.periodicity >= kMinPeriodicity && in.f0Hz >= 55.0 && in.f0Hz <= 1000.0)
                updateMelody (in.f0Hz, in.loudnessDb);
            average (levelMed, in.loudnessDb, mediumSeconds, kMediumTauS, aMedium);
            mediumSeconds += dt;
            average (levelSlow, in.loudnessDb, slowSeconds, kSlowTauS, aSlow);
            const double toneDb = cleanDb (in.brightDb, brightNoise) - in.loudnessDb;
            measuredNow = true;
            measuredTilt = toneDb;
            average (tilt, normaliseVowel (in.vowelCell, toneDb), slowSeconds, kSlowTauS, aSlow);
            slowSeconds += dt;
        }

        if (activeSeconds < kWarmupS || slowSeconds < kSlowWarmupS)
            return;

        if (! refsValid)
        {
            levelMedRef = levelMed;
            levelSlowRef = levelSlow;
            depthRef = depth;
            refsValid = true;
        }
        if (! pitchRefValid && ! pinned && pitchSeconds >= kSlowWarmupS)
        {
            pitchMedRef = pitchMed;
            pitchSlowRef = pitchSlow;
            pitchRefValid = true;
        }

        // Deficits against the level this voice would have here, near the microphone, at this pitch.
        const double slope = (pitchRefValid && pitchSeconds >= kSlowWarmupS) ? melodySlope() : 0.0;
        const double expectedMed = slope * std::clamp (pitchMed - pitchMedRef, -kMelodyMaxInterval, kMelodyMaxInterval);
        const double expectedSlow = slope * std::clamp (pitchSlow - pitchSlowRef, -kMelodyMaxInterval, kMelodyMaxInterval);
        const double fastDb = powerToDb (eLevelFast);
        const double deficitFast = std::max (0.0, levelMedRef + expectedMed - fastDb);
        const double deficitMed = std::max (0.0, levelMedRef + expectedMed - levelMed);
        const double deficitSlow = std::max (0.0, levelSlowRef + expectedSlow - levelSlow);

        if (! tiltRefValid && deficitSlow < kHoldLowDb)
        {
            tiltRef = tilt;
            tiltRefValid = true;
        }
        const double eTilt = tiltRefValid
                                 ? smoothstep ((tiltRef - tilt) / (kTiltSlope * std::max (deficitSlow, 3.0)), 0.3, 0.8)
                                 : 0.0;
        const double effortNow = eTilt * smoothstep (deficitSlow, 1.0, 3.0) * (1.0 - smoothstep (depthRef - depth, 2.0, 6.0));
        effortValue = effortNow + aEvidence * (effortValue - effortNow);
        acceptValue = effortNow + aAccept * (acceptValue - effortNow);
        const double guard = clamp01 (cfg.guard);
        const double accept = guard * smoothstep (acceptValue, 0.5, 0.9);

        // References follow the voice near the reference level, and below it only on sustained
        // evidence of lower effort. The vowel offsets and the melody slope learn with the same weight.
        const double u = 1.0 - smoothstep (std::max ({ deficitFast, deficitMed, deficitSlow }), kHoldLowDb, kHoldHighDb)
                                   * (1.0 - accept);
        learnWeight = u;
        refSeconds += dt;
        const double a = (refSeconds < kRefTauS - 0.3) ? std::exp (-1.0 / ((0.3 + refSeconds) * fs)) : aRef;
        const double k = (1.0 - a) * u * (1.0 + kAcceptBoost * accept);
        if (! pinned)
        {
            levelMedRef += k * (levelMed - levelMedRef);
            levelSlowRef += k * (levelSlow - levelSlowRef);
            depthRef += k * (depth - depthRef);
            if (pitchRefValid)
            {
                pitchMedRef += k * (pitchMed - pitchMedRef);
                pitchSlowRef += k * (pitchSlow - pitchSlowRef);
            }
        }
        if (tiltRefValid && ! tiltPinned)
            tiltRef += k * (tilt - tiltRef);

        deficitValue = deficitMed;
        const double w = 1.0 - std::min (1.0, kProtection * guard * effortValue);
        const double room = std::max (0.0, std::min (std::min (levelMed, fastDb) - noiseDb - kVoiceAboveFloorDb,
                                                     levelMedRef - noiseDb - kLiftedFloorBelowRefDb));
        const double target = std::clamp (clamp01 (cfg.amount) * w * deficitMed * smoothstep (deficitMed, 3.0, 8.0),
                                          0.0, std::min (std::max (cfg.maxGainDb, 0.0), room));
        const double ar = (target < gain) ? aFall : aRise;
        gain = target + ar * (gain - target);
    }

    /** Gain to apply (dB, before the global Amount). */
    [[nodiscard]] double gainDb() const noexcept { return gain; }
    /** Low-frequency restoration (dB) for the proximity shelf. */
    [[nodiscard]] double toneGainDb (double proximity) const noexcept { return clamp01 (proximity) * gain; }
    [[nodiscard]] double effort() const noexcept { return effortValue; }
    [[nodiscard]] double deficitDb() const noexcept { return deficitValue; }
    [[nodiscard]] double levelDb() const noexcept { return levelMed; }
    [[nodiscard]] double tiltDb() const noexcept { return tilt; }
    [[nodiscard]] double pitchSemitones() const noexcept { return pitchMed; }
    [[nodiscard]] double depthDb() const noexcept { return depth; }
    [[nodiscard]] double levelReferenceDb() const noexcept { return levelMedRef; }
    [[nodiscard]] double slowLevelDb() const noexcept { return levelSlow; }
    /** True once the vowel-nucleus level has been measured (0.25 s of nuclei). */
    [[nodiscard]] bool hasSlowLevel() const noexcept { return slowSeconds >= kSlowWarmupS; }
    [[nodiscard]] double slowLevelReferenceDb() const noexcept { return levelSlowRef; }
    /** Background level: the phrase floor, or the minimum of the non-periodic frames where that is lower (dB). */
    [[nodiscard]] double noiseLevelDb() const noexcept { return noiseValue; }
    /** True if the last sample entered the vowel averages, and its tilt before the vowel normalisation (READ TAKE). */
    [[nodiscard]] bool measuredVowel() const noexcept { return measuredNow; }
    [[nodiscard]] double measuredTiltDb() const noexcept { return measuredTilt; }
    /** Tilt reference; the present tilt while there is none yet. */
    [[nodiscard]] double tiltReferenceDb() const noexcept { return tiltRefValid ? tiltRef : tilt; }
    /** Tilt reference to save with a session: NaN unless Learn pinned it. */
    [[nodiscard]] double pinnedTiltDb() const noexcept
    {
        return tiltPinned ? tiltRef : std::numeric_limits<double>::quiet_NaN();
    }
    [[nodiscard]] double depthReferenceDb() const noexcept { return depthRef; }
    /** Pitch reference in semitones re 100 Hz, or NaN when there is none yet. */
    [[nodiscard]] double pitchReferenceSemitones() const noexcept
    {
        return pitchRefValid ? pitchMedRef : std::numeric_limits<double>::quiet_NaN();
    }
    /** Learnt level change per semitone of melody (dB/st). */
    [[nodiscard]] double melodySlope() const noexcept
    {
        return std::clamp ((covPitchLevel + kMelodyPriorWeight * kMelodyPriorSlope) / (varPitch + kMelodyPriorWeight),
                           0.0, kMelodyMaxSlope);
    }
    [[nodiscard]] bool isPinned() const noexcept { return pinned; }
    [[nodiscard]] bool hasReference() const noexcept { return refsValid; }

private:
    /** Coefficient of an average that starts cumulatively (50 ms at the first value) and settles at
        tau; `seconds` is the time averaged so far. */
    [[nodiscard]] double coefficient (double seconds, double tau, double steady) const noexcept
    {
        return (seconds < tau - 0.05) ? std::exp (-1.0 / ((0.05 + seconds) * fs)) : steady;
    }

    /** dB-domain average with a cumulative start: the first value is taken as is, not from 0 dB. */
    void average (double& state, double value, double seconds, double tau, double steady) const noexcept
    {
        if (seconds == 0.0)
            state = value;
        state = value + coefficient (seconds, tau, steady) * (state - value);
    }

    /** Pitch averages matched with the levels, and the running regression of level on pitch
        (weighted covariance, learnt near the reference). */
    void updateMelody (double f0Hz, double levelDb) noexcept
    {
        if (f0Hz != cachedF0)
        {
            cachedF0 = f0Hz;
            cachedSemitones = 12.0 * std::log2 (f0Hz / 100.0);
        }
        const double st = cachedSemitones;
        average (pitchMed, st, pitchSeconds, kMediumTauS, aMedium);
        average (pitchSlow, st, pitchSeconds, kSlowTauS, aSlow);
        pitchSeconds += dt;

        if (melodySeconds == 0.0)
        {
            meanPitch = st;
            meanLevel = levelDb;
        }
        const double k = (1.0 - coefficient (melodySeconds, kMelodyTauS, aMelody)) * (melodySeconds < 1.0 ? 1.0 : learnWeight);
        const double dp = st - meanPitch, dl = levelDb - meanLevel;
        meanPitch += k * dp;
        meanLevel += k * dl;
        varPitch += k * (dp * (st - meanPitch) - varPitch);
        covPitchLevel += k * (dp * (levelDb - meanLevel) - covPitchLevel);
        melodySeconds += dt;
    }

    /** Vowel normalisation (section 12.8): value - o_c once the vowel's offset is known. */
    double normaliseVowel (int cell, double value) noexcept
    {
        if (rawSeconds == 0.0)
            rawTilt = value;
        const double weight = (rawSeconds < 1.0) ? 1.0 : learnWeight;
        rawTilt += (1.0 - coefficient (rawSeconds, kRawTauS, aRaw)) * weight * (value - rawTilt);
        rawSeconds += dt;
        if (cell < 0 || cell >= FormantTracker::kCells || rawSeconds < 0.5)
            return value;
        auto& c = cells[(std::size_t) cell];
        if (c.seconds == 0.0)
        {
            if (weight < 0.5)
                return value; // never heard near the reference: unknown
            c.offset = value - rawTilt;
        }
        c.offset += (1.0 - coefficient (c.seconds, kCellTauS, aCell)) * weight * ((value - rawTilt) - c.offset);
        c.seconds += dt * weight;
        return (c.seconds >= kCellWarmupS) ? value - c.offset : value;
    }

    /** Band level with its noise floor removed (power subtraction, at most -15 dB). */
    static double cleanDb (double levelDb, double floorDb) noexcept
    {
        const double p = dbToPower (levelDb);
        return powerToDb (std::max (p - dbToPower (floorDb), 0.03 * p));
    }

    struct VowelCell
    {
        double offset = 0.0, seconds = 0.0;
    };

    double fs = 48000.0, dt = 1.0 / 48000.0;
    MinStatistics brightFloor, noiseFloor;
    double aLevelFast = 0.0, aTracker = 0.0, aDepth = 0.0, aRef = 0.0, aEvidence = 0.0, aAccept = 0.0;
    double aMedium = 0.0, aSlow = 0.0, aRaw = 0.0, aCell = 0.0, aMelody = 0.0;
    double aRise = 0.0, aFall = 0.0, cachedResponse = -1.0;

    double eLevelFast = 0.0;
    double levelMed = 0.0, levelSlow = 0.0, tilt = 0.0;
    double mediumSeconds = 0.0, slowSeconds = 0.0, lowRun = 0.0;
    double pitchMed = 0.0, pitchSlow = 0.0, pitchSeconds = 0.0, cachedF0 = 0.0, cachedSemitones = 0.0;
    double meanPitch = 0.0, meanLevel = 0.0, varPitch = 0.0, covPitchLevel = 0.0, melodySeconds = 0.0;
    std::array<VowelCell, FormantTracker::kCells> cells {};
    double rawTilt = 0.0, rawSeconds = 0.0, learnWeight = 1.0;
    double peakTrack = 0.0, valleyTrack = 0.0, depth = 0.0;
    bool trackersStarted = false;
    double activeSeconds = 0.0, refSeconds = 0.0, elapsed = 0.0;
    double levelMedRef = 0.0, levelSlowRef = 0.0, tiltRef = 0.0, depthRef = 0.0, pitchMedRef = 0.0, pitchSlowRef = 0.0;
    bool refsValid = false, tiltRefValid = false, pitchRefValid = false, pinned = false, tiltPinned = false;
    double gain = 0.0;
    double effortValue = 0.0, acceptValue = 0.0, deficitValue = 0.0;
    double noiseValue = -110.0, measuredTilt = 0.0;
    bool measuredNow = false;
};

} // namespace zygote::dsp

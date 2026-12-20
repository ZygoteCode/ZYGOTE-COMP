#pragma once

#include "DSP/Core/MinStatistics.h"
#include "DSP/Core/OnePole.h"
#include "DSP/Spectral/FormantTracker.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::dsp
{
/** I — Distance Compensation, docs/DSP_MATHEMATICS.md section 12.

    Restores the level a voice has close to the microphone when the talker moves away, while
    leaving deliberate changes of vocal effort largely alone. Every cue is measured on active,
    voiced speech only (whispers, consonants and pops freeze the estimate) and relative to the
    talker's own close reference, never as an absolute threshold. Breaths are excluded by the
    phrase-memory low-level state, except when "low-level" voiced sound lasts more than 0.6 s
    (leaky count): that is a softer or farther passage, not a breath (breaths last 0.2-0.6 s).

    Cues (all averaged in dB, with a cumulative-average start):
      level   L_m  K-weighted level over vowel nuclei, 0.6 s: drives the gain. (v0.2.0 used a
                   150/600 ms power envelope, which chased word-to-word level changes: a -5 dB
                   passage showed deficits of up to 12 dB and the gain rose on them. A dB average
                   over every voiced frame was tried next and rejected: syllable onsets and decays
                   pulled it ~12 dB below the vowels and made it noisy and slow.)
      slow    L_s  the same over vowel nuclei, 2 s: the level matched in time with T and P
      tilt    T    L(> 3 kHz) - L(body), each band first cleaned of its own noise floor (minimum
                   statistics over 8 s, power subtraction, at most -15 dB), over vowel nuclei,
                   2 s. Falls when the talker speaks more softly (spectral tilt steepens with lower
                   effort), stays put or rises when only the distance grows.
      pitch   P    F0 in semitones (YIN tracker) over periodic vowel nuclei, 2 s. Vocal effort
                   raises F0 (about 5 Hz/dB, Lienard & Di Benedetto 1999; F0 "substantially
                   affected", Traunmuller & Eriksson 2000); a change of distance does not. Not used
                   in the Singing mode, where F0 follows the melody.
      depth   M    peak-to-valley range of the vocalic envelope (250 ms trackers, 1 s smoothing):
                   secondary room cue that can only reduce the effort evidence.

    Vowel normalisation (v0.3, section 12.8): the tilt of a nucleus depends on the vowel (measured on
    20 VocalSet singers: the tilt spread across the five vowels is 3.4 dB SD, as large as the effect
    of 6-10 dB of effort). Each nucleus frame is labelled with a vowel cell (formant tracker, F1 x
    F2) and its tilt is compared with the talker's own typical tilt for that vowel:
    T_n = T - o_c, o_c = average of (T - X) over the cell's frames, X = the raw tilt average over
    all nuclei (tau 4 s); both averages learn only while the references do (weight u, so a distance
    or effort change does not leak into them); the cell average starts cumulatively and is used
    after 0.3 s of that vowel. With the vowel spread removed, T and L_s average over
    kSlowTauS = 0.8 s of nuclei (2 s before), so a change is read about 2.5 times sooner. Tilt
    frames count only while the high band stands >= 3 dB above its own noise floor (closer, the
    noise-cleaned level is floor-limited and reads darker). Measured alternatives (M10 quick
    metrics): normalising the level too made the omni distance residuals 2-3 dB worse; an 8 dB gate
    removed the softer voice's darker frames, i.e. the effort cue itself (leak up to 46 %); without
    any gate the omni 8 -> 25 cm residual rose from 3.5 to 6 dB.

    References (L_m,ref, L_s,ref, T_ref, P_ref, M_ref) are matched typical values, tracked together
    by one symmetric average (tau 4 s, 0.3 s at the start) with the update weight
    u = 1 - S(max(D_f, D_m, D_s); 3, 6) (1 - guard eps) and the rate raised by (1 + 2 guard eps):
    near or above the reference they follow the voice; for a deficit of 6 dB or more they follow only
    as far as the deficit is explained by effort, so a distance drop never becomes the new normal,
    while a softer passage with clear effort evidence is accepted up to 2.5 times faster. (A fixed
    2 s average helped effort as much but also absorbed small distance changes and slow drifts:
    measured, omni 8 -> 25 cm residual 2.7 -> 4.0 dB; the raise only acts with evidence.) The fast deficit D_f (150 ms power
    level against the same reference) sees a fresh drop at once; the slower ones keep the
    references still through the louder words of a softer passage. "Learn" pins them.
        deficits   D_m = L_m,ref - L_m (gain),  D_s = L_s,ref - L_s,  D_T = T_ref - T,
                   D_P = P_ref - P (semitones),  D_M = M_ref - M
        evidence   e_T = S(D_T / (k_e max(D_s, 3)); 0.3, 0.8)      k_e = 0.2 dB/dB
                   e_P = S(D_P / (k_p max(D_s, 3)); 0.3, 0.8)      k_p = 0.25 st/dB
                   eps = [1 - (1 - e_T)(1 - e_P)] S(D_s; 1, 3) (1 - S(D_M; 2, 6)), smoothed 0.5 s
        weight     w   = 1 - guard eps
                         (tried and rejected: treating a new deficit as effort until the evidence had
                         1 s of nuclei to form; it lowered the gain during the first seconds of an
                         effort change by only ~0.15 dB but halved it during the first seconds of a
                         distance change)
        target     G*  = amount w D_m S(D_m; 3, 8), clamped to [0, maxGain] and to the noise margin
                         min(min(L_m, L_fast) - floor - 12, L_m,ref - floor - 25)
                         (deficits below ~5 dB are left to the leveler: there the cues are too small to
                         tell effort from distance; measured, this halved the leak of -5 dB effort
                         changes without reducing the correction of real distance changes)
        gain       G   rises with the response time, falls four times faster, holds in pauses
        tone       LF shelf = proximity * G
    k_e: measured on the synthetic voice, effort changes with the 0.4-0.7 dB/dB alpha-ratio slope
    of the literature move T by 0.25-0.45 dB/dB offline, but the engine (nuclei, references that
    accept a softer passage) sees about 0.2; moving away from a cardioid moves T by -0.29..-0.38
    dB/dB, and an omni distance change leaves it unchanged (k_e = 0.2 creates no false effort
    evidence there, measured). k_p: half of the low end of Lienard's slope expressed in semitones
    (5 Hz/dB is 0.4-0.7 st/dB at 120-200 Hz), deliberately conservative. To validate on real
    voices. */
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
        bool usePitch = true;  // false in the Singing mode
    };

    struct Inputs
    {
        bool active;
        double lowLevel;
        double voiced;         // 0..1, clear voicing (body band >= HF band + 6 dB)
        double plosive;        // 0..1; pops freeze every cue
        double loudnessPower;  // K-weighted power (linear)
        double loudnessDb;     // K-weighted level, dB (10 ms envelope)
        double hiDb;           // instantaneous L(> 3 kHz), dB (15 ms envelope)
        double bodyDb;         // instantaneous L(body band), dB (15 ms envelope)
        double vocalicDb;
        double floorDb;
        bool nucleus;          // inside a vocalic nucleus (syllable engine's detector)
        int vowelCell;         // FormantTracker cell, -1 when unknown
        double f0Hz;           // YIN estimate (held between analyses)
        double periodicity;    // 0..1
    };

    static constexpr double kTiltSlope = 0.2;          // k_e, dB of tilt per dB of level (effort)
    static constexpr double kPitchSlope = 0.25;        // k_p, semitones per dB of level (effort)
    static constexpr double kVoiceAboveFloorDb = 12.0;
    static constexpr double kLiftedFloorBelowRefDb = 25.0;
    static constexpr double kWarmupS = 0.5;
    static constexpr double kRefTauS = 4.0;
    static constexpr double kSlowTauS = 0.8;     // with vowel normalisation (v0.2: 2 s)
    static constexpr double kPitchTauS = 2.0;    // F0: intonation, not the vowel, dominates its spread
    static constexpr double kRawTauS = 4.0;      // raw nucleus average X used by the vowel offsets
    static constexpr double kCellTauS = 2.0;     // vowel offset average, in that vowel's own nucleus time
    static constexpr double kCellWarmupS = 0.3;
    static constexpr bool kNormaliseLevel = false;
    static constexpr double kTiltSnrDb = 3.0;    // high band above its noise floor for a tilt frame
    static constexpr double kMediumTauS = 0.6;
    static constexpr double kLowRunS = 0.6;
    static constexpr double kSlowWarmupS = 0.25;
    static constexpr double kMinPeriodicity = 0.7;
    static constexpr double kAcceptBoost = 2.0;   // reference rate x (1 + 2 guard eps)

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        dt = 1.0 / fs;
        aLevelFast = onePoleCoefficient (0.150, fs);
        aTracker = onePoleCoefficient (0.250, fs);
        aDepth = onePoleCoefficient (1.0, fs);
        aRef = onePoleCoefficient (kRefTauS, fs);
        aEffort = onePoleCoefficient (0.5, fs);
        aSlow = onePoleCoefficient (kSlowTauS, fs);
        aPitch = onePoleCoefficient (kPitchTauS, fs);
        aMedium = onePoleCoefficient (kMediumTauS, fs);
        hiFloor.prepare (fs);
        bodyFloor.prepare (fs);
        cachedResponse = -1.0;
        reset();
    }

    void reset() noexcept
    {
        eLevelFast = 0.0;
        levelMed = levelSlow = tilt = pitch = 0.0;
        mediumSeconds = slowSeconds = pitchSeconds = 0.0;
        lowRun = 0.0;
        rawTilt = rawLevel = rawSeconds = 0.0;
        cells = {};
        lastWeight = 1.0;
        hiFloor.reset();
        bodyFloor.reset();
        peakTrack = valleyTrack = depth = 0.0;
        trackersStarted = false;
        activeSeconds = 0.0;
        refSeconds = 0.0;
        if (! pinned)
        {
            levelMedRef = levelSlowRef = tiltRef = depthRef = pitchRef = 0.0;
            refsValid = pitchRefValid = false;
        }
        gain = 0.0;
        effortValue = 0.0;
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
        pitchRef = pitch;
        refsValid = pinned = true;
        return true;
    }

    /** Restores pinned references (from a saved session). A NaN pitch means "no pitch reference". */
    void setPinnedReferences (double levelMedDb, double levelSlowDb, double tiltDb, double depthDb, double pitchSt) noexcept
    {
        levelMedRef = levelMedDb;
        levelSlowRef = levelSlowDb;
        tiltRef = tiltDb;
        depthRef = depthDb;
        pitchRefValid = std::isfinite (pitchSt);
        pitchRef = pitchRefValid ? pitchSt : 0.0;
        refsValid = pinned = true;
    }

    /** Returns to automatic reference tracking. */
    void unpin() noexcept { pinned = false; }

    void process (const Inputs& in, const Config& cfg) noexcept
    {
        if (cfg.responseS != cachedResponse)
        {
            cachedResponse = cfg.responseS;
            const double tau = std::clamp (cfg.responseS, 0.05, 30.0);
            aRise = onePoleCoefficient (tau, fs);
            aFall = onePoleCoefficient (std::max (0.05, 0.25 * tau), fs);
        }

        // Band noise floors (every sample: the minimum over 8 s finds the pauses and gaps).
        const double nHi = hiFloor.process (in.hiDb);
        const double nBody = bodyFloor.process (in.bodyDb);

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

        // Matched slow measures inside vowel nuclei: onsets, decays and room tails of a softer voice
        // have their high band near the noise floor and read brighter than the vowel.
        if (in.nucleus)
        {
            double tiltNow = cleanDb (in.hiDb, nHi) - cleanDb (in.bodyDb, nBody);
            double levelNow = in.loudnessDb;
            normaliseVowel (in.vowelCell, tiltNow, levelNow);
            average (levelMed, levelNow, mediumSeconds, kMediumTauS, aMedium);
            // The tilt is measured only while the high band stands clear of its own noise floor:
            // closer to it the noise-cleaned level is floor-limited and reads darker than the vowel,
            // which a far, weak voice would turn into false effort evidence (found on the omni
            // distance corpus once vowel normalisation had made the tilt precise enough to see it).
            const double startS = slowSeconds;
            if (in.hiDb - nHi >= kTiltSnrDb || slowSeconds == 0.0)
                average (tilt, tiltNow, slowSeconds, kSlowTauS, aSlow);
            slowSeconds = startS;
            average (levelSlow, levelNow, slowSeconds, kSlowTauS, aSlow);
            if (in.periodicity >= kMinPeriodicity && in.f0Hz >= 55.0 && in.f0Hz <= 1000.0)
                average (pitch, 12.0 * std::log2 (in.f0Hz / 100.0), pitchSeconds, kPitchTauS, aPitch);
        }

        if (activeSeconds < kWarmupS || slowSeconds < kSlowWarmupS)
            return;

        if (! refsValid)
        {
            levelMedRef = levelMed;
            levelSlowRef = levelSlow;
            tiltRef = tilt;
            depthRef = depth;
            refsValid = true;
        }
        if (! pitchRefValid && ! pinned && pitchSeconds >= kSlowWarmupS)
        {
            pitchRef = pitch;
            pitchRefValid = true;
        }

        const double deficitMed = std::max (0.0, levelMedRef - levelMed);
        const double deficitSlow = std::max (0.0, levelSlowRef - levelSlow);
        const double scale = std::max (deficitSlow, 3.0);
        const double eTilt = smoothstep ((tiltRef - tilt) / (kTiltSlope * scale), 0.3, 0.8);
        const double ePitch = (cfg.usePitch && pitchRefValid && pitchSeconds >= kSlowWarmupS)
                                  ? smoothstep ((pitchRef - pitch) / (kPitchSlope * scale), 0.3, 0.8)
                                  : 0.0;
        const double effortNow = (1.0 - (1.0 - eTilt) * (1.0 - ePitch)) * smoothstep (deficitSlow, 1.0, 3.0)
                                 * (1.0 - smoothstep (depthRef - depth, 2.0, 6.0));
        effortValue = effortNow + aEffort * (effortValue - effortNow);

        if (! pinned)
        {
            refSeconds += dt;
            const double a = (refSeconds < kRefTauS - 0.3) ? std::exp (-1.0 / ((0.3 + refSeconds) * fs)) : aRef;
            const double deficitFast = std::max (0.0, levelMedRef - powerToDb (eLevelFast));
            const double u = 1.0 - smoothstep (std::max ({ deficitFast, deficitMed, deficitSlow }), 3.0, 6.0)
                                       * (1.0 - clamp01 (cfg.guard) * effortValue);
            const double k = (1.0 - a) * u * (1.0 + kAcceptBoost * clamp01 (cfg.guard) * effortValue);
            lastWeight = u;
            levelMedRef += k * (levelMed - levelMedRef);
            levelSlowRef += k * (levelSlow - levelSlowRef);
            tiltRef += k * (tilt - tiltRef);
            depthRef += k * (depth - depthRef);
            if (pitchRefValid)
                pitchRef += k * (pitch - pitchRef);
        }

        deficitValue = deficitMed;
        const double w = 1.0 - clamp01 (cfg.guard) * effortValue;
        const double room = std::max (0.0, std::min (std::min (levelMed, powerToDb (eLevelFast)) - in.floorDb - kVoiceAboveFloorDb,
                                                     levelMedRef - in.floorDb - kLiftedFloorBelowRefDb));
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
    [[nodiscard]] double pitchSemitones() const noexcept { return pitch; }
    [[nodiscard]] double depthDb() const noexcept { return depth; }
    [[nodiscard]] double levelReferenceDb() const noexcept { return levelMedRef; }
    [[nodiscard]] double slowLevelDb() const noexcept { return levelSlow; }
    /** True once the vowel-nucleus level has been measured (0.25 s of nuclei). */
    [[nodiscard]] bool hasSlowLevel() const noexcept { return slowSeconds >= kSlowWarmupS; }
    [[nodiscard]] double slowLevelReferenceDb() const noexcept { return levelSlowRef; }
    [[nodiscard]] double tiltReferenceDb() const noexcept { return tiltRef; }
    [[nodiscard]] double depthReferenceDb() const noexcept { return depthRef; }
    /** Pitch reference in semitones re 100 Hz, or NaN when there is none yet. */
    [[nodiscard]] double pitchReferenceSemitones() const noexcept { return pitchRefValid ? pitchRef : std::nan (""); }
    [[nodiscard]] bool isPinned() const noexcept { return pinned; }
    [[nodiscard]] bool hasReference() const noexcept { return refsValid; }

private:
    /** Vowel normalisation (section 12.8): replaces x by x - o_c once the vowel's offset is known.
        The raw average and the offsets learn only as fast as the references (weight u). */
    void normaliseVowel (int cell, double& tiltValue, double& levelValue) noexcept
    {
        const double rawT = tiltValue, rawL = levelValue;
        if (rawSeconds == 0.0)
        {
            rawTilt = rawT;
            rawLevel = rawL;
        }
        const double aRaw = (rawSeconds < kRawTauS - 0.05) ? std::exp (-1.0 / ((0.05 + rawSeconds) * fs))
                                                           : std::exp (-1.0 / (kRawTauS * fs));
        const double kRaw = (1.0 - aRaw) * (rawSeconds < 1.0 ? 1.0 : lastWeight);
        rawTilt += kRaw * (rawT - rawTilt);
        rawLevel += kRaw * (rawL - rawLevel);
        rawSeconds += dt;
        if (cell < 0 || cell >= FormantTracker::kCells || rawSeconds < 0.5)
            return;
        auto& c = cells[(std::size_t) cell];
        if (c.seconds == 0.0)
        {
            c.tilt = rawT - rawTilt;
            c.level = rawL - rawLevel;
        }
        const double aCell = (c.seconds < kCellTauS - 0.05) ? std::exp (-1.0 / ((0.05 + c.seconds) * fs))
                                                            : std::exp (-1.0 / (kCellTauS * fs));
        const double kCell = (1.0 - aCell) * (c.seconds < kCellWarmupS ? 1.0 : lastWeight);
        c.tilt += kCell * ((rawT - rawTilt) - c.tilt);
        c.level += kCell * ((rawL - rawLevel) - c.level);
        c.seconds += dt;
        if (c.seconds >= kCellWarmupS)
        {
            tiltValue = rawT - c.tilt;
            if (kNormaliseLevel)
                levelValue = rawL - c.level;
        }
    }

    /** dB-domain average with a cumulative-average start: the first value is taken as is, the
        averaging time then grows to tau. `seconds` counts the samples averaged so far. */
    void average (double& state, double value, double& seconds, double tau, double steadyCoefficient) noexcept
    {
        if (seconds == 0.0)
            state = value; // dB averages start from the first value, not from 0 dB
        const double a = (seconds < tau - 0.05) ? std::exp (-1.0 / ((0.05 + seconds) * fs)) : steadyCoefficient;
        state = value + a * (state - value);
        seconds += dt;
    }

    /** Band level with its noise floor removed (power subtraction, at most -15 dB). */
    static double cleanDb (double levelDb, double floorDb) noexcept
    {
        const double p = dbToPower (levelDb);
        return powerToDb (std::max (p - dbToPower (floorDb), 0.03 * p));
    }

    double fs = 48000.0, dt = 1.0 / 48000.0;
    MinStatistics hiFloor, bodyFloor;
    double aLevelFast = 0.0, aTracker = 0.0, aDepth = 0.0, aRef = 0.0, aEffort = 0.0, aSlow = 0.0, aMedium = 0.0, aPitch = 0.0;
    struct VowelCell
    {
        double tilt = 0.0, level = 0.0, seconds = 0.0;
    };
    std::array<VowelCell, FormantTracker::kCells> cells {};
    double rawTilt = 0.0, rawLevel = 0.0, rawSeconds = 0.0, lastWeight = 1.0;
    double aRise = 0.0, aFall = 0.0, cachedResponse = -1.0;

    double eLevelFast = 0.0;
    double levelMed = 0.0, levelSlow = 0.0, tilt = 0.0, pitch = 0.0;
    double mediumSeconds = 0.0, slowSeconds = 0.0, pitchSeconds = 0.0, lowRun = 0.0;
    double peakTrack = 0.0, valleyTrack = 0.0, depth = 0.0;
    bool trackersStarted = false;
    double activeSeconds = 0.0, refSeconds = 0.0;
    double levelMedRef = 0.0, levelSlowRef = 0.0, tiltRef = 0.0, depthRef = 0.0, pitchRef = 0.0;
    bool refsValid = false, pitchRefValid = false, pinned = false;
    double gain = 0.0;
    double effortValue = 0.0, deficitValue = 0.0;
};

} // namespace zygote::dsp

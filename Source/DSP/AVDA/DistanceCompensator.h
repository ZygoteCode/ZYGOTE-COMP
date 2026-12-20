#pragma once

#include "DSP/Core/MinStatistics.h"
#include "DSP/Core/OnePole.h"

#include <algorithm>

namespace zygote::dsp
{
/** I — Distance Compensation, docs/DSP_MATHEMATICS.md section 12.

    Restores the level a voice has close to the microphone when the talker moves away, while
    leaving deliberate changes of vocal effort largely alone. Every cue is measured on active,
    voiced speech only (whispers, consonants and pops freeze the estimate) and relative to the talker's
    own close reference, never as an absolute threshold. Breaths are excluded by the phrase-memory
    low-level state, except when "low-level" voiced sound lasts more than 0.6 s (leaky count): that
    is a softer or farther passage, not a breath (breaths last 0.2-0.6 s). Without this exception the
    first seconds after any level drop were invisible to the engine until the 2 s phrase level had
    caught up, and only the loudest syllables of a soft passage were measured (found with the tilt
    and deficit telemetry).

      level  L  gated K-weighted power (150 ms attack / 600 ms release), dB
      tilt   T  L(> 3 kHz) - L(body), each band first cleaned of its own noise floor (minimum
                statistics over 8 s, power subtraction, at most -15 dB), then averaged in dB
                (300 ms). Without the noise subtraction the high band of a softer voice sinks into
                the room noise, which props it up and hides the darker tilt (measured with a
                -66 dBFS floor: a -12 dB effort change showed 1.4 dB of tilt drop instead of 4.2).
                The per-frame tilt differs by several dB from vowel to vowel, so T is averaged over
                2 s (about ten vowels; 300 ms, tried first, swung by +-4 dB and buried a 3.6 dB
                effort change). The effort evidence compares T with a level measured on the same
                time scale, L_s (K-weighted level averaged in dB over 2 s), so that during a change
                both move together and their ratio is right from the start.
                T falls when the talker speaks more
                softly (spectral tilt steepens with lower vocal effort), stays put or rises when
                only the distance grows (the direct sound keeps its spectrum; a directional
                microphone loses its low-frequency proximity boost). Averaging the dB ratio,
                rather than taking the ratio of two averaged powers, matters: with power averages
                the old (louder) content dominates both bands until it has decayed, so a tilt
                change showed up ~2 s after the level change it belongs to (measured), long
                enough for the gain to rise on what was in fact an effort change.
      depth  M  peak-to-valley range of the vocalic envelope (250 ms trackers, 1 s smoothing):
                falls as the room fills the gaps between syllables (lower direct-to-reverberant
                ratio at larger distance). Secondary cue only: modulation depth moves with the
                DRR only in the far zone, and deterministic blind DRR estimators are unreliable
                (ACE challenge), so M can only reduce the effort evidence, never create gain.

    References (L_ref, T_ref, M_ref) are matched typical values, tracked together by one
    symmetric average (tau 4 s) with the update weight u = 1 - S(max(D, D_s); 3, 6) (1 - guard eps): near
    or above the reference they follow the voice; for a deficit of 6 dB or more they follow only
    as far as the deficit is explained by effort (and the guard asks for it), so a distance drop
    never becomes the new normal, while a deliberately softer passage is accepted within seconds.
    With the guard at 0 every drop is compensated, like a plain upward leveler towards the close
    level. "Learn" pins them. Acquisition: the averaging time grows from 0.3 s to 4 s over the
    first seconds of voice (cumulative-average start), so the references settle quickly instead
    of lagging the voice by several dB for the first ~10 s.
    (A first design tracked the references upwards only, at the loudest moments: since louder
    speech is brighter, the tilt reference became the tilt of the most effortful syllables and
    ordinary speech read as "lower effort" all the time, which suppressed the compensation.)
        deficit    D   = L_ref - L (gain),  D_s = L_s,ref - L_s,  D_T = T_ref - T,  D_M = M_ref - M
        effort     eps = S(D_T / (k_e max(D_s, 3 dB)); 0.3, 0.8) S(D_s; 1, 3) (1 - S(D_M; 2, 6)), smoothed 0.5 s
        weight     w   = 1 - guard eps
        target     G*  = amount w D S(D; 1, 4), clamped to [0, maxGain] and to the noise margin
                       min(min(L, L_fast) - floor - 12, L_ref - floor - 25): the voice is at least
                       12 dB above the floor before it is lifted, and the lifted floor stays at least
                       25 dB below the close voice (a relative version of WebRTC AGC2's noise
                       ceiling). L_fast (150 ms symmetric) makes the margin shrink as soon as the
                       voice drops, not after the 600 ms release of L.
        gain       G   follows G* while voice is active: rising with the response time, falling
                       four times faster (a talker who comes back close is not over-boosted for
                       long); held in pauses, so background noise is not modulated by speech
                       activity (comodulation is the main cost of fast gain control)
        tone       LF shelf = proximity * G (a directional microphone's proximity boost fades
                       with distance; restoring it in proportion to the level restored)
    k_e = 0.3 dB of this tilt per dB of K-weighted level. Measured on the synthetic voice (M10):
    an effort change that moves the alpha ratio by the 0.4-0.7 dB/dB reported in the literature
    (RESEARCH §8.2) moves this tilt by 0.25-0.45 dB/dB, while a talker moving away from a cardioid
    moves it by -0.29..-0.38 dB/dB (brighter). With thresholds 0.3-0.8 the evidence starts at a
    tilt slope of 0.09 dB/dB and is full at 0.24 dB/dB. To validate on real voices. */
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
        double voiced;         // 0..1, clear voicing (body band >= HF band + 6 dB); anything less
                               // (consonants, whispers, fricatives over a vowel) freezes every cue
        double plosive;        // 0..1; pops freeze every cue (their LF energy would read as a darker,
                               // louder voice)
        double loudnessPower;  // K-weighted power (linear)
        double loudnessDb;     // K-weighted level, dB (10 ms envelope)
        double hiDb;           // instantaneous L(> 3 kHz), dB (15 ms envelope)
        double bodyDb;         // instantaneous L(body band), dB (15 ms envelope)
        double vocalicDb;
        double floorDb;
        bool nucleus;          // inside a vocalic nucleus (from the syllable engine's detector)
    };

    static constexpr double kEffortTiltSlope = 0.3; // k_e, dB of tilt per dB of level (effort)
    static constexpr double kVoiceAboveFloorDb = 12.0;
    static constexpr double kLiftedFloorBelowRefDb = 25.0;
    static constexpr double kWarmupS = 0.5;
    static constexpr double kRefTauS = 4.0;
    static constexpr double kSlowTauS = 2.0;
    static constexpr double kLowRunS = 0.6;
    static constexpr double kSlowWarmupS = 0.25;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        aLevelAttack = onePoleCoefficient (0.150, fs);
        aLevelRelease = onePoleCoefficient (0.600, fs);
        aLevelFast = onePoleCoefficient (0.150, fs);
        aSlow = onePoleCoefficient (kSlowTauS, fs);
        aTracker = onePoleCoefficient (0.250, fs);
        aDepth = onePoleCoefficient (1.0, fs);
        hiFloor.prepare (fs);
        bodyFloor.prepare (fs);
        aRef = onePoleCoefficient (kRefTauS, fs);
        aEffort = onePoleCoefficient (0.5, fs);
        cachedResponse = -1.0;
        reset();
    }

    void reset() noexcept
    {
        eLevel = eLevelFast = 0.0;
        tilt = levelSlow = 0.0;
        slowSeconds = 0.0;
        lowRun = 0.0;
        hiFloor.reset();
        bodyFloor.reset();
        peakTrack = valleyTrack = depth = 0.0;
        trackersStarted = false;
        activeSeconds = 0.0;
        if (! pinned)
        {
            levelRef = levelSlowRef = tiltRef = depthRef = 0.0;
            refsValid = false;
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
        levelRef = levelDb();
        levelSlowRef = levelSlow;
        tiltRef = tiltDb();
        depthRef = depth;
        refsValid = pinned = true;
        return true;
    }

    /** Restores pinned references (from a saved session). */
    void setPinnedReferences (double levelDbValue, double levelSlowDbValue, double tiltDbValue, double depthDbValue) noexcept
    {
        levelRef = levelDbValue;
        levelSlowRef = levelSlowDbValue;
        tiltRef = tiltDbValue;
        depthRef = depthDbValue;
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
            lowRun = std::min (1.0, lowRun + 1.0 / fs);
        else
            lowRun = std::max (0.0, lowRun - 0.25 / fs);
        const bool voice = voicedSound && (in.lowLevel < 0.5 || lowRun >= kLowRunS);
        if (voice)
        {
            activeSeconds += 1.0 / fs;
            const double aLevel = (in.loudnessPower > eLevel) ? aLevelAttack : aLevelRelease;
            eLevel = in.loudnessPower + aLevel * (eLevel - in.loudnessPower);
            eLevelFast = in.loudnessPower + aLevelFast * (eLevelFast - in.loudnessPower);
            // Slow matched measures (2 s, cumulative-average start): tilt and level in dB, taken
            // inside vocalic nuclei only. Onsets, decays and room tails of a softer voice have their
            // high band near the noise floor and read brighter than the vowel, which hid most of an
            // effort change (measured with the tilt telemetry).
            if (in.nucleus)
            {
                const double tiltNow = cleanDb (in.hiDb, nHi) - cleanDb (in.bodyDb, nBody);
                if (slowSeconds == 0.0)
                {
                    tilt = tiltNow; // dB averages start from the first value, not from 0 dB
                    levelSlow = in.loudnessDb;
                }
                const double aS = (slowSeconds < kSlowTauS - 0.05) ? std::exp (-1.0 / ((0.05 + slowSeconds) * fs)) : aSlow;
                slowSeconds += 1.0 / fs;
                tilt = tiltNow + aS * (tilt - tiltNow);
                levelSlow = in.loudnessDb + aS * (levelSlow - in.loudnessDb);
            }

            if (! trackersStarted)
            {
                peakTrack = valleyTrack = in.vocalicDb;
                trackersStarted = true;
            }
            peakTrack = std::max (in.vocalicDb, in.vocalicDb + aTracker * (peakTrack - in.vocalicDb));
            valleyTrack = std::min (in.vocalicDb, in.vocalicDb + aTracker * (valleyTrack - in.vocalicDb));
            const double range = peakTrack - valleyTrack;
            depth = range + aDepth * (depth - range);

            // Warm-up: half a second of voice, a quarter of a second of it inside vowel nuclei (the
            // references would otherwise start from averages that have hardly seen a vowel).
            if (activeSeconds >= kWarmupS && slowSeconds >= kSlowWarmupS)
            {
                const double L = levelDb(), T = tiltDb();
                if (! refsValid)
                {
                    levelRef = L;
                    levelSlowRef = levelSlow;
                    tiltRef = T;
                    depthRef = depth;
                    refsValid = true;
                }

                const double deficitRaw = std::max (0.0, levelRef - L);
                const double deficitSlow = std::max (0.0, levelSlowRef - levelSlow);
                const double tiltDrop = tiltRef - T;
                const double depthDrop = depthRef - depth;
                // Evidence needs an established slow deficit: with a small one the ratio would turn
                // half a dB of tilt fluctuation into full "effort" evidence (found: it suppressed the
                // compensation during the first seconds of a talker moving away).
                const double effortNow = smoothstep (tiltDrop / (kEffortTiltSlope * std::max (deficitSlow, 3.0)), 0.3, 0.8)
                                         * smoothstep (deficitSlow, 1.0, 3.0) * (1.0 - smoothstep (depthDrop, 2.0, 6.0));
                effortValue = effortNow + aEffort * (effortValue - effortNow);

                if (! pinned)
                {
                    const double sinceWarmup = activeSeconds - kWarmupS;
                    const double a = (sinceWarmup < kRefTauS - 0.3) ? std::exp (-1.0 / ((0.3 + sinceWarmup) * fs)) : aRef;
                    // The update weight uses the larger of the two deficits: the fast one alone dips
                    // below 3 dB on every louder word, which let the references follow a softer
                    // passage and absorb its tilt change (measured: 3.5 dB of tilt drop reduced to
                    // ~0.5 dB); the slow one alone lags a fresh drop by seconds, during which the
                    // references followed a talker moving away.
                    const double u = 1.0 - smoothstep (std::max (deficitRaw, deficitSlow), 3.0, 6.0)
                                               * (1.0 - clamp01 (cfg.guard) * effortValue);
                    const double k = (1.0 - a) * u;
                    levelRef += k * (L - levelRef);
                    levelSlowRef += k * (levelSlow - levelSlowRef);
                    tiltRef += k * (T - tiltRef);
                    depthRef += k * (depth - depthRef);
                }

                deficitValue = deficitRaw;
                const double w = 1.0 - clamp01 (cfg.guard) * effortValue;
                const double room = std::max (0.0, std::min (std::min (L, powerToDb (eLevelFast)) - in.floorDb - kVoiceAboveFloorDb,
                                                             levelRef - in.floorDb - kLiftedFloorBelowRefDb));
                const double target = std::clamp (clamp01 (cfg.amount) * w * deficitRaw * smoothstep (deficitRaw, 1.0, 4.0),
                                                  0.0, std::min (std::max (cfg.maxGainDb, 0.0), room));
                const double a = (target < gain) ? aFall : aRise;
                gain = target + a * (gain - target);
            }
        }
        // Pauses and breaths: hold.
    }

    /** Gain to apply (dB, before the global Amount). */
    [[nodiscard]] double gainDb() const noexcept { return gain; }
    /** Low-frequency restoration (dB) for the proximity shelf. */
    [[nodiscard]] double toneGainDb (double proximity) const noexcept { return clamp01 (proximity) * gain; }
    [[nodiscard]] double effort() const noexcept { return effortValue; }
    [[nodiscard]] double deficitDb() const noexcept { return deficitValue; }
    [[nodiscard]] double levelDb() const noexcept { return powerToDb (eLevel); }
    [[nodiscard]] double tiltDb() const noexcept { return tilt; }
    [[nodiscard]] double depthDb() const noexcept { return depth; }
    [[nodiscard]] double levelReferenceDb() const noexcept { return levelRef; }
    [[nodiscard]] double slowLevelDb() const noexcept { return levelSlow; }
    [[nodiscard]] double slowLevelReferenceDb() const noexcept { return levelSlowRef; }
    [[nodiscard]] double tiltReferenceDb() const noexcept { return tiltRef; }
    [[nodiscard]] double depthReferenceDb() const noexcept { return depthRef; }
    [[nodiscard]] bool isPinned() const noexcept { return pinned; }
    [[nodiscard]] bool hasReference() const noexcept { return refsValid; }

private:
    /** Band level with its noise floor removed (power subtraction, at most -15 dB). */
    static double cleanDb (double levelDb, double floorDb) noexcept
    {
        const double p = dbToPower (levelDb);
        return powerToDb (std::max (p - dbToPower (floorDb), 0.03 * p));
    }

    double fs = 48000.0;
    MinStatistics hiFloor, bodyFloor;
    double aLevelAttack = 0.0, aLevelRelease = 0.0, aLevelFast = 0.0, aTracker = 0.0, aDepth = 0.0, aRef = 0.0, aEffort = 0.0, aSlow = 0.0;
    double aRise = 0.0, aFall = 0.0, cachedResponse = -1.0;

    double eLevel = 0.0, eLevelFast = 0.0, tilt = 0.0, levelSlow = 0.0, slowSeconds = 0.0, lowRun = 0.0;
    double peakTrack = 0.0, valleyTrack = 0.0, depth = 0.0;
    bool trackersStarted = false;
    double activeSeconds = 0.0;
    double levelRef = 0.0, levelSlowRef = 0.0, tiltRef = 0.0, depthRef = 0.0;
    bool refsValid = false, pinned = false;
    double gain = 0.0;
    double effortValue = 0.0, deficitValue = 0.0;
};

} // namespace zygote::dsp

#pragma once

#include "DSP/Core/OnePole.h"

#include <algorithm>

namespace zygote::dsp
{
/** I — Distance Compensation, docs/DSP_MATHEMATICS.md section 12.

    Restores the level a voice has close to the microphone when the talker moves away, while
    leaving deliberate changes of vocal effort largely alone. Every cue is measured on active,
    voiced speech only (whispers and consonants freeze the estimate) and relative to the talker's
    own close reference, never as an absolute threshold:

      level  L  gated K-weighted power (150 ms attack / 600 ms release), dB
      tilt   T  L(> 3 kHz) - L(body), 500 ms: falls when the talker speaks more softly (spectral
                tilt steepens with lower vocal effort), stays put or rises when only the distance
                grows (the direct sound keeps its spectrum; a directional microphone loses its
                low-frequency proximity boost)
      depth  M  peak-to-valley range of the vocalic envelope (250 ms trackers, 1 s smoothing):
                falls as the room fills the gaps between syllables (lower direct-to-reverberant
                ratio at larger distance). Secondary cue only: modulation depth moves with the
                DRR only in the far zone, and deterministic blind DRR estimators are unreliable
                (ACE challenge), so M can only reduce the effort evidence, never create gain.

    References (L_ref, T_ref, M_ref) move together: up towards the current values (tau 3 s) when
    the level is at or above L_ref; down (tau 20 s) only in proportion to the effort evidence, so a
    distance drop never becomes the new normal; "learn" pins them.
        deficit    D   = L_ref - L,  D_T = T_ref - T,  D_M = M_ref - M
        effort     eps = S(D_T / (k_e max(D, 2 dB)); 0.35, 0.85) (1 - S(D_M; 2, 6))
        weight     w   = 1 - guard eps
        target     G*  = amount w D S(D; 1, 4), clamped to [0, maxGain] and to the noise margin
                       min(L, L_fast) - floor - 20 dB (L_fast: 150 ms symmetric, so the margin
                       shrinks as soon as the voice drops, not after the 600 ms release of L)
        gain       G   follows G* while voice is active: rising with the response time, falling
                       four times faster (a talker who comes back close is not over-boosted for
                       long); held in pauses, so background noise is not modulated by speech
                       activity (comodulation is the main cost of fast gain control)
        tone       LF shelf = proximity * G (a directional microphone's proximity boost fades
                       with distance; restoring it in proportion to the level restored)
    k_e is the tilt change per dB of level change caused by vocal effort: 0.4, the low end of the
    0.4-0.7 dB/dB alpha-ratio slope reported for vocal loudness variation (RESEARCH section 12);
    a design assumption to validate, since the bands used here differ from the alpha ratio's. */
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
        double voiced;         // 0..1; unvoiced stretches (consonants, whispers) freeze every cue
        double loudnessPower;  // K-weighted power (linear)
        double bodyPower;
        double hiPower;
        double vocalicDb;
        double floorDb;
    };

    static constexpr double kEffortTiltSlope = 0.4; // k_e, dB of tilt per dB of level (effort)
    static constexpr double kSnrMarginDb = 20.0;
    static constexpr double kWarmupS = 0.5;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        aLevelAttack = onePoleCoefficient (0.150, fs);
        aLevelRelease = onePoleCoefficient (0.600, fs);
        aLevelFast = onePoleCoefficient (0.150, fs);
        aTilt = onePoleCoefficient (0.500, fs);
        aTracker = onePoleCoefficient (0.250, fs);
        aDepth = onePoleCoefficient (1.0, fs);
        aUp = onePoleCoefficient (3.0, fs);
        aDown = onePoleCoefficient (20.0, fs);
        cachedResponse = -1.0;
        reset();
    }

    void reset() noexcept
    {
        eLevel = eLevelFast = eBody = eHi = 0.0;
        peakTrack = valleyTrack = depth = 0.0;
        trackersStarted = false;
        activeSeconds = 0.0;
        if (! pinned)
        {
            levelRef = tiltRef = depthRef = 0.0;
            refsValid = false;
        }
        gain = 0.0;
        effortValue = 0.0;
        deficitValue = 0.0;
    }

    /** Pins the references to the cues measured now (the talker is close). */
    bool learnReference() noexcept
    {
        if (activeSeconds < kWarmupS)
            return false;
        levelRef = levelDb();
        tiltRef = tiltDb();
        depthRef = depth;
        refsValid = pinned = true;
        return true;
    }

    /** Restores pinned references (from a saved session). */
    void setPinnedReferences (double level, double tilt, double depthDb) noexcept
    {
        levelRef = level;
        tiltRef = tilt;
        depthRef = depthDb;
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

        const bool voice = in.active && in.lowLevel < 0.5 && in.voiced > 0.5;
        if (voice)
        {
            activeSeconds += 1.0 / fs;
            const double aLevel = (in.loudnessPower > eLevel) ? aLevelAttack : aLevelRelease;
            eLevel = in.loudnessPower + aLevel * (eLevel - in.loudnessPower);
            eLevelFast = in.loudnessPower + aLevelFast * (eLevelFast - in.loudnessPower);
            eBody = in.bodyPower + aTilt * (eBody - in.bodyPower);
            eHi = in.hiPower + aTilt * (eHi - in.hiPower);

            if (! trackersStarted)
            {
                peakTrack = valleyTrack = in.vocalicDb;
                trackersStarted = true;
            }
            peakTrack = std::max (in.vocalicDb, in.vocalicDb + aTracker * (peakTrack - in.vocalicDb));
            valleyTrack = std::min (in.vocalicDb, in.vocalicDb + aTracker * (valleyTrack - in.vocalicDb));
            const double range = peakTrack - valleyTrack;
            depth = range + aDepth * (depth - range);

            if (activeSeconds >= kWarmupS)
            {
                const double L = levelDb(), T = tiltDb();
                if (! refsValid)
                {
                    levelRef = L;
                    tiltRef = T;
                    depthRef = depth;
                    refsValid = true;
                }

                const double deficitRaw = std::max (0.0, levelRef - L);
                const double tiltDrop = tiltRef - T;
                const double depthDrop = depthRef - depth;
                effortValue = smoothstep (tiltDrop / (kEffortTiltSlope * std::max (deficitRaw, 2.0)), 0.35, 0.85)
                              * (1.0 - smoothstep (depthDrop, 2.0, 6.0));

                if (! pinned)
                {
                    if (L >= levelRef)
                    {
                        levelRef = L + aUp * (levelRef - L);
                        tiltRef = T + aUp * (tiltRef - T);
                        depthRef = depth + aUp * (depthRef - depth);
                    }
                    else
                    {
                        const double k = (1.0 - aDown) * effortValue;
                        levelRef += k * (L - levelRef);
                        tiltRef += k * (T - tiltRef);
                        depthRef += k * (depth - depthRef);
                    }
                }

                deficitValue = deficitRaw;
                const double w = 1.0 - clamp01 (cfg.guard) * effortValue;
                const double room = std::max (0.0, std::min (L, powerToDb (eLevelFast)) - in.floorDb - kSnrMarginDb);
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
    [[nodiscard]] double tiltDb() const noexcept { return powerToDb (eHi) - powerToDb (eBody); }
    [[nodiscard]] double depthDb() const noexcept { return depth; }
    [[nodiscard]] double levelReferenceDb() const noexcept { return levelRef; }
    [[nodiscard]] double tiltReferenceDb() const noexcept { return tiltRef; }
    [[nodiscard]] double depthReferenceDb() const noexcept { return depthRef; }
    [[nodiscard]] bool isPinned() const noexcept { return pinned; }
    [[nodiscard]] bool hasReference() const noexcept { return refsValid; }

private:
    double fs = 48000.0;
    double aLevelAttack = 0.0, aLevelRelease = 0.0, aLevelFast = 0.0, aTilt = 0.0, aTracker = 0.0, aDepth = 0.0, aUp = 0.0, aDown = 0.0;
    double aRise = 0.0, aFall = 0.0, cachedResponse = -1.0;

    double eLevel = 0.0, eLevelFast = 0.0, eBody = 0.0, eHi = 0.0;
    double peakTrack = 0.0, valleyTrack = 0.0, depth = 0.0;
    bool trackersStarted = false;
    double activeSeconds = 0.0;
    double levelRef = 0.0, tiltRef = 0.0, depthRef = 0.0;
    bool refsValid = false, pinned = false;
    double gain = 0.0;
    double effortValue = 0.0, deficitValue = 0.0;
};

} // namespace zygote::dsp

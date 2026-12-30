#pragma once

#include "DSP/Core/OnePole.h"

#include <algorithm>

namespace zygote::dsp
{
/** H — Syllable-Synchronous Gain (SSG), docs/DSP_MATHEMATICS.md section 11.

    Brings strong and weak syllables towards a common level without flattening each syllable's
    own envelope. One gain value per syllable, held over its vocalic nucleus:

      1. nucleus detection on the vocalic level V (body band, 15 ms mean power, dB) with dB
         hysteresis Delta: a nucleus starts when V rises Delta above the minimum since the last
         nucleus (voiced, active, not a breath, not a plosive, 12 dB above the noise floor); a dip
         of Delta followed by a rise of Delta inside a voiced stretch is a syllable boundary; a fall
         of Delta + 3 dB below the nucleus peak, or the loss of the gate, ends it;
      2. syllable level L_k = maximum of a short-term loudness proxy over the nucleus core (V
         within 3 dB of its peak): K-weighted mean power with a symmetric 10 ms time constant.
         The maximum of short-term loudness predicts the loudness of speech (Moore-Glasberg).
         Their asymmetric smoothing (about 22 ms attack, 50 ms release) was tried and rejected:
         a peak-riding follower approaches its steady state at the rate of its release, so the
         estimate of a steady vowel kept creeping up for ~150 ms and the gain drifted inside the
         nucleus (measured: 0.6-0.9 dB). The symmetric 10 ms envelope is stable within 0.1 dB
         after ~50 ms, early enough for the transition to fit inside a 40 ms lookahead.
         A first estimate 10 ms into the nucleus may only cut: an early estimate is
         biased low, so a boost computed from it would overshoot on the onset of a weak syllable.
         Boosts wait for a mature estimate (25 ms, or the loudness falling 0.5 dB from its
         maximum); the estimate is refined whenever it grows by 0.25 dB, during the first 100 ms
         of the nucleus only: later growth (a crescendo on a sung note) is the performer's and is
         not followed, so a long note keeps the gain decided at its start. When a nucleus starts
         at a boundary inside a voiced stretch (no gap: legato syllables, or a dip in a sung note)
         the previous syllable's gain is the prior: it is kept until the new estimate exists and
         is only lowered before maturity (otherwise every such boundary would drop a boost for
         ~25 ms: measured as 1.2 dB of gain variation inside sung notes);
      3. reference T_k = mu + (2q - 1) sigma, from a robust recursive estimate of the recent
         syllable levels: mu_k = mu + alpha clip(L_k - mu, +-2.5 sigma), MAD_k = MAD +
         alpha (min(|L_k - mu|, 2.5 sigma) - MAD), sigma = 1.25 MAD, alpha = 2 / (N + 1) for a
         context of N syllables. q = Target: 0.5 aims at the typical level, 0 at the weak
         syllables (mu - sigma, about the 16th percentile of a normal spread), 1 at the strong
         ones (mu + sigma, about the 84th). A window quantile
         (median of the last N) was rejected: with alternating strong/weak stress its value
         flips between the two levels as the window slides, so the syllables trade places
         instead of meeting; the recursive estimate moves by at most alpha 2.5 sigma per
         syllable (a shouted syllable cannot drag it) and has no such flip;
      4. target gain g*_k = s sgn(d) max(0, |d| - tol), d = T_k - L_k: deviations inside the
         tolerance keep their natural stress contrast, larger ones are corrected by the fraction s
         (never past the reference); clamped to [-maxCut, +maxBoost] and, for boosts, to the room
         above the noise floor, L_k - floor - 20 dB;
      5. the gain moves to g*_k with the transition time constant tau_t and is then constant over
         the nucleus; between nuclei (consonants, gaps, pauses) it relaxes towards 0 dB with
         3 tau_t, so consonants keep their own level instead of inheriting the previous
         syllable's gain. With lookahead the whole trajectory is applied to delayed audio, so the
         transition precedes the syllable at the output.
    Deterministic, bounded (|g| <= max(maxBoost, maxCut)), no allocation, no recognition. */
class SyllableLeveler
{
public:
    struct Config
    {
        double amount = 0.0;          // s in [0, 1]
        double target = 0.5;          // q in [0, 1]
        double maxBoostDb = 6.0;
        double maxCutDb = 6.0;
        double sensitivityDb = 4.0;   // Delta
        int contextSyllables = 9;     // N (3..25)
        double transitionS = 0.010;   // tau_t
        double toleranceDb = 1.0;     // tol, dead band around the reference
    };

    struct Inputs
    {
        double vocalicDb;   // V: body-band level, dB
        double loudnessDb;  // K-weighted level, dB
        double voiced;      // 0..1 voicing proxy (body dominance over the HF band)
        double floorDb;
        bool active;
        double lowLevel;    // 0..1 breath / low-level state
        double plosive;     // 0..1 plosive confidence
    };

    static constexpr int kMaxContext = 25;
    static constexpr int kWarmupSyllables = 3;
    static constexpr double kSnrMarginDb = 20.0;
    static constexpr double kGateAboveFloorDb = 12.0;
    static constexpr double kLowRunS = 0.6;

    void prepare (double sampleRate) noexcept
    {
        fs = sampleRate;
        invFs = 1.0 / fs;
        minNucleusSamples = (long) (0.040 * fs);
        estimateSamples = (long) (0.010 * fs);
        matureSamples = (long) (0.025 * fs);
        refineSamples = (long) (0.100 * fs);
        cachedTransitionS = -1.0;
        reset();
    }

    void reset() noexcept
    {
        state = State::Idle;
        minSinceEnd = 0.0;
        peak = valley = peakLoudness = 0.0;
        elapsed = 0;
        estimated = mature = carried = false;
        preMatureCap = 0.0;
        count = 0;
        mu = 0.0;
        mad = 2.4;
        gain = targetGain = 0.0;
        lastSyllableDb = referenceDb = kFloorDb;
        finished = false;
        syllables = 0;
        lowRun = 0.0;
    }

    /** Starts from syllables already known (a take that was read): their typical level and spread. */
    void seed (double typicalDb, double spread) noexcept
    {
        mu = typicalDb;
        mad = std::max (spread, 0.0) / 1.25;
        count = std::max (count, kWarmupSyllables);
    }

    /** Per-sample update; returns the syllable gain in dB (before the global Amount). */
    double process (const Inputs& in, const Config& cfg) noexcept
    {
        updateCoefficients (cfg.transitionS);
        finished = false;
        const double delta = std::clamp (cfg.sensitivityDb, 1.0, 20.0);
        // Breaths are excluded through the phrase-memory low-level state, but voiced "low-level"
        // sound that lasts more than 0.6 s (leaky count) is a softer passage, not a breath (0.2-0.6 s).
        const bool voicedSound = in.active && in.plosive < 0.5 && in.voiced > 0.5;
        if (voicedSound && in.lowLevel >= 0.5)
            lowRun = std::min (1.0, lowRun + invFs);
        else
            lowRun = std::max (0.0, lowRun - 0.25 * invFs);
        const bool gate = voicedSound && (in.lowLevel < 0.5 || lowRun >= kLowRunS)
                          && (in.vocalicDb - in.floorDb) > kGateAboveFloorDb;

        if (state == State::Idle)
        {
            minSinceEnd = std::min (minSinceEnd, in.vocalicDb);
            if (gate && in.vocalicDb > minSinceEnd + delta)
                startNucleus (in, false);
        }
        else
        {
            ++elapsed;
            if (in.vocalicDb > peak)
            {
                peak = in.vocalicDb;
                valley = in.vocalicDb;
            }
            if (elapsed < refineSamples && in.vocalicDb >= peak - 3.0 && in.loudnessDb > peakLoudness)
            {
                peakLoudness = in.loudnessDb;
                if (estimated && peakLoudness > lastSyllableDb + 0.25)
                    setTarget (in, cfg); // the syllable turned out louder than estimated so far
            }
            valley = std::min (valley, in.vocalicDb);

            if (! estimated && elapsed >= estimateSamples)
            {
                estimated = true;
                setTarget (in, cfg);
            }
            if (estimated && ! mature && (elapsed >= matureSamples || in.loudnessDb < peakLoudness - 0.5))
            {
                mature = true;
                setTarget (in, cfg);
            }

            if (elapsed >= minNucleusSamples && peak - valley >= delta && in.vocalicDb - valley >= delta && gate)
            {
                finish (cfg);         // boundary inside a voiced stretch: dip, then rise
                startNucleus (in, true);
            }
            else if (in.vocalicDb < peak - (delta + 3.0) || ! gate)
            {
                if (elapsed >= minNucleusSamples)
                    finish (cfg);
                state = State::Idle;
                minSinceEnd = in.vocalicDb;
            }
        }

        // Transition to the syllable target inside a nucleus (a boundary-started nucleus keeps
        // moving towards the carried-over target until its own estimate exists); relaxation
        // towards 0 dB between nuclei and in pauses.
        if (state == State::Nucleus && (estimated || carried))
            gain = targetGain + aTransition * (gain - targetGain);
        else
            gain *= aValley;
        return gain;
    }

    [[nodiscard]] double gainDb() const noexcept { return gain; }
    [[nodiscard]] bool inNucleus() const noexcept { return state == State::Nucleus; }
    [[nodiscard]] double lastSyllableLevelDb() const noexcept { return lastSyllableDb; }
    [[nodiscard]] double referenceLevelDb() const noexcept { return referenceDb; }
    /** Robust estimate of the recent syllable levels: centre (dB) and spread (sigma, dB). */
    [[nodiscard]] double typicalLevelDb() const noexcept { return mu; }
    [[nodiscard]] double spreadDb() const noexcept { return 1.25 * mad; }
    /** True on the sample where a syllable was finished (its level entered the estimate). */
    [[nodiscard]] bool syllableFinished() const noexcept { return finished; }
    [[nodiscard]] long syllableCount() const noexcept { return syllables; }
    /** True once enough syllables were heard for the typical level to be used. */
    [[nodiscard]] bool knowsSyllables() const noexcept { return count >= kWarmupSyllables; }

private:
    enum class State
    {
        Idle,
        Nucleus
    };

    void updateCoefficients (double transitionS) noexcept
    {
        if (transitionS == cachedTransitionS)
            return;
        cachedTransitionS = transitionS;
        const double tau = std::clamp (transitionS, 0.001, 0.5);
        aTransition = onePoleCoefficient (tau, fs);
        aValley = onePoleCoefficient (3.0 * tau, fs);
    }

    void startNucleus (const Inputs& in, bool fromBoundary) noexcept
    {
        state = State::Nucleus;
        peak = valley = in.vocalicDb;
        peakLoudness = in.loudnessDb;
        elapsed = 0;
        estimated = mature = false;
        carried = fromBoundary;
        preMatureCap = fromBoundary ? targetGain : 0.0;
    }

    void setTarget (const Inputs& in, const Config& cfg) noexcept
    {
        lastSyllableDb = peakLoudness;
        if (count < kWarmupSyllables)
        {
            targetGain = 0.0; // no reference yet: the first syllables pass untouched
            return;
        }
        referenceDb = mu + (2.0 * clamp01 (cfg.target) - 1.0) * spreadDb();
        const double d = referenceDb - peakLoudness;
        const double excess = std::max (0.0, std::abs (d) - std::max (cfg.toleranceDb, 0.0));
        const double boostRoom = std::max (0.0, peakLoudness - in.floorDb - kSnrMarginDb);
        const double hi = std::min (std::max (cfg.maxBoostDb, 0.0), boostRoom);
        const double lo = -std::max (cfg.maxCutDb, 0.0);
        targetGain = std::clamp (clamp01 (cfg.amount) * (d < 0.0 ? -excess : excess), lo, hi);
        if (! mature)
            targetGain = std::min (targetGain, preMatureCap);
    }

    void finish (const Config& cfg) noexcept
    {
        const double alpha = 2.0 / (std::clamp (cfg.contextSyllables, 3, kMaxContext) + 1.0);
        if (count == 0)
        {
            mu = peakLoudness;
        }
        else
        {
            const double deviation = peakLoudness - mu;
            const double limit = 2.5 * std::max (spreadDb(), 0.5);
            mu += alpha * std::clamp (deviation, -limit, limit);
            mad += alpha * (std::min (std::abs (deviation), limit) - mad);
        }
        ++count;
        finished = true;
        ++syllables;
    }

    double fs = 48000.0, invFs = 1.0 / 48000.0, lowRun = 0.0;
    long minNucleusSamples = 0, estimateSamples = 0, matureSamples = 0, refineSamples = 0;
    double aTransition = 0.0, aValley = 0.0, cachedTransitionS = -1.0;

    State state = State::Idle;
    double minSinceEnd = 0.0, peak = 0.0, valley = 0.0, peakLoudness = 0.0;
    long elapsed = 0;
    bool estimated = false, mature = false, carried = false;
    double preMatureCap = 0.0;
    int count = 0;
    double mu = 0.0, mad = 2.4;
    double gain = 0.0, targetGain = 0.0;
    double lastSyllableDb = kFloorDb, referenceDb = kFloorDb;
    bool finished = false;
    long syllables = 0;
};

} // namespace zygote::dsp

#pragma once

#include "DSP/Loudness/EarLoudness.h"
#include "DSP/Loudness/FrictionLaw.h"
#include "DSP/Loudness/LoudnessModel.h"
#include "DSP/Meters/LoudnessTarget.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>

namespace zygote::dsp
{
/** Clock of 10 ms ticks. It follows the host's timeline while that is known (a tick ends where the host sample is a
    multiple of the tick), so two playbacks from the same place take the same decisions, and runs free otherwise. */
class TickClock
{
public:
    void prepare (double sampleRate) noexcept
    {
        length = std::max (1, (int) std::lround (LoudnessModel::kTickSeconds * sampleRate));
        phase = 0;
    }
    void reset() noexcept { phase = 0; }
    /** The next sample is this one of the host's timeline. */
    void align (std::int64_t hostSample) noexcept { phase = (int) (((hostSample % length) + length) % length); }
    /** True on the last sample of a tick. */
    bool step() noexcept
    {
        if (++phase < length)
            return false;
        phase = 0;
        return true;
    }
    [[nodiscard]] int samplesPerTick() const noexcept { return length; }

private:
    int length = 480, phase = 0;
};

/** Smart loudness (v0.5): one gain, at the end of the chain, that brings every phrase to one loudness and the whole to
    the loudness target, docs/DSP_MATHEMATICS.md section 18.

    Every 10 ms the ear's loudness l of the signal before the gain (EarLoudness) is given to the friction law, which
    moves the gain only when the voice asks for it more than the movement would be heard. The loudness aimed at is

        l* = U + rest + c,   U = usual loudness of this voice (mean in sones over what is voice, 40 s of memory)
        rest = 0 without a target;  target - L + D with one: L = sliding BS.1770 loudness of the same signal,
        D = loudness the true-peak limiter takes away (from its gain reduction, 3 s)
        c: keeps the phrase gain from changing the loudness of the whole. Loud phrases are held back sooner than soft
           ones are lifted, which would leave the total about 1.5 LU short; c moves until the mean of 10^((g - rest)/10),
           weighted with the power of the voice, is 1 (8 s)

    so phrase loudness and delivery loudness are one decision and one gain: it is computed from the signal before it,
    nothing is measured after it and nothing follows it but the limiter. Depth leaves +-9 (1 - depth)^1.5 dB around l*
    to the performer. A phrase is lifted only as far as its background allows (roomDb): one that is softer than that
    counts as only so much too soft.

    Until half a second of voice has been heard the gain stays where it started: 0 dB, or the gain known from the last
    playback (start). Then a voice heard for the first time is put at its gain at rest in one go, at the first moment a
    movement is hard to hear (half a second later at the latest), and in its first 3 s a movement costs less: nobody
    has got used to a level yet. One tick of delay (the gain is drawn as a straight line between ticks); no latency. */
class SmartLoudness
{
public:
    static constexpr double kReferenceSeconds = 40.0, kReferenceStartSeconds = 0.5, kSettleSeconds = 3.0;
    static constexpr double kMaxRestDb = 24.0, kMaxLimiterLossDb = 4.0;
    static constexpr int kMinTargetBlocks = 4; // 0.7 s of sound before the delivery loudness means anything
    static constexpr double kBalanceSeconds = 8.0, kMaxBalanceDb = 4.0;
    static constexpr double kPlaceAudibility = 0.35, kPlaceSeconds = 0.5;

    void prepare (double sampleRate)
    {
        fs = sampleRate > 0.0 ? sampleRate : 48000.0;
        ear.prepare (fs);
        delivery.prepare (fs);
        ticksPerSample = 1.0 / std::max (1, (int) std::lround (LoudnessModel::kTickSeconds * fs));
        aLoss = onePoleCoefficient (3.0, fs);
        reset();
    }

    void reset() noexcept { start (0.0, false); }

    /** Starts afresh from a gain. known: it is the gain this voice had, not just where the stage happens to be. */
    void start (double gainDb, bool known) noexcept
    {
        ear.reset();
        delivery.reset();
        law.reset();
        motion.reset();
        gain = goal = std::clamp (gainDb, FrictionLaw::kLowDb, FrictionLaw::kHighDb);
        step = 0.0;
        sones = heard = 0.0;
        settled = known ? kSettleSeconds : 0.0;
        rest = known ? std::clamp (gainDb, -kMaxRestDb, kMaxRestDb) : 0.0;
        restKnown = false;
        placed = known;
        following = false;
        waiting = 0.0;
        balance = voicePower = tickPower = 0.0;
        powerIn = powerOut = 0.0;
        loudness = EarLoudness::kSilenceDb;
        usableSamples = samples = 0;
        lastUsable = false;
    }

    /** Playback starts or jumps: the phrase that was playing is not the one that comes. The gain goes back to rest, what
        is known of the voice stays. */
    void jump() noexcept
    {
        if (! placed || ! restKnown)
            return;
        gain = goal = rest + balance;
        step = 0.0;
        law.reset();
    }

    /** Another gain is in use (a take that was read): this stage goes on listening and would go on from there. */
    void follow (double gainDb) noexcept
    {
        gain = goal = gainDb;
        step = 0.0;
        following = placed = true;
        settled = kSettleSeconds;
    }

    struct Inputs
    {
        const double* frame;        // the signal before the gain (and before the output knob), one sample per channel
        int numChannels;
        double targetLufs;          // NaN: no target
        double outputGainDb;        // the output knob: part of what is delivered
        bool usable;                // active voice, no breath, no pop
        double roomDb;              // how far a phrase may be lifted above the gain at rest (its background)
        double limiterReductionDb;  // what the true-peak limiter is doing (0 when off)
        bool tick;                  // last sample of a 10 ms tick
    };

    /** One sample; returns the gain in dB. */
    double process (const Inputs& in, double depth) noexcept
    {
        ear.push (in.frame[0], in.numChannels > 1 ? in.frame[1] : 0.0);
        delivery.push (in.frame, in.numChannels);
        const double p = delivery.lastPower();
        powerIn = p + aLoss * (powerIn - p);
        const double q = in.limiterReductionDb > 0.0 ? p * dbToPower (-in.limiterReductionDb) : p;
        powerOut = q + aLoss * (powerOut - q);
        tickPower += p;
        ++samples;
        usableSamples += in.usable ? 1 : 0;
        gain += step;
        if (in.tick)
        {
            const bool usable = 2 * usableSamples > samples;
            const double power = tickPower / samples;
            samples = usableSamples = 0;
            tickPower = 0.0;
            loudness = ear.evaluate();
            goal = decide (in, depth, lastUsable, power); // the window is centred about one tick ago, like these flags
            lastUsable = usable;
            step = (goal - gain) * ticksPerSample;
            if (step == 0.0 || std::abs (goal - gain) < 1.0e-9)
            {
                gain = goal;
                step = 0.0;
            }
        }
        return gain;
    }

    [[nodiscard]] double gainDb() const noexcept { return gain; }
    /** Gain at rest: what brings the usual loudness to the target (0 without one). */
    [[nodiscard]] double restDb() const noexcept { return rest; }
    /** True once the gain at rest has been measured on this voice: it can be kept for the next time (start). */
    [[nodiscard]] bool knowsRest() const noexcept { return restKnown && placed && knowsVoice(); }
    /** Loudness of the signal before the gain over the last window. */
    [[nodiscard]] double loudnessDb() const noexcept { return loudness; }
    /** Usual loudness of the voice before the gain (EarLoudness scale); -120 before anything was heard. */
    [[nodiscard]] double usualLoudnessDb() const noexcept { return LoudnessModel::fromSones (sones); }
    [[nodiscard]] bool knowsVoice() const noexcept { return heard >= kReferenceStartSeconds; }

private:
    double decide (const Inputs& in, double depth, bool usable, double power) noexcept
    {
        constexpr double dt = LoudnessModel::kTickSeconds;
        const double variance = motion.push (loudness);
        const double usual = usualLoudnessDb();
        const double below = heard > 0.0 ? usual - loudness : 0.0;
        const double w = usable && loudness > -100.0 ? LoudnessModel::presence (below) : 0.0;

        if (std::isfinite (in.targetLufs))
        {
            if (delivery.numGatedBlocks() >= kMinTargetBlocks && std::isfinite (delivery.lufs()))
            {
                const double loss = powerOut > 0.0 ? std::clamp (powerToDb (powerIn) - powerToDb (powerOut), 0.0, kMaxLimiterLossDb) : 0.0;
                rest = std::clamp (in.targetLufs - in.outputGainDb - delivery.lufs() + loss, -kMaxRestDb, kMaxRestDb);
                restKnown = true;
            }
        }
        else
        {
            rest = 0.0;
            restKnown = true;
        }

        if (w > 0.0)
        {
            const double n = LoudnessModel::toSones (loudness);
            heard = std::min (heard + w * dt, kReferenceSeconds);
            sones += (n - sones) * w * dt / heard;
            voicePower += (power - voicePower) * w * dt / heard;
            settled = std::min (settled + w * dt, kSettleSeconds);
        }
        if (! knowsVoice() || ! restKnown)
            return goal;
        const double audibility = LoudnessModel::audibility (below, variance);
        if (! placed)
        {
            waiting += dt;
            if (audibility > kPlaceAudibility && waiting < kPlaceSeconds)
                return goal;
            placed = true;
            law.reset();
            return rest;
        }

        if (following)
        {
            following = false;
            law.reset();
            balance = 0.0;
        }
        const double early = settled >= kSettleSeconds ? 1.0 : 0.1 + 0.9 * settled / kSettleSeconds;
        const double price = LoudnessModel::kPriceLive * early * audibility;
        const double tolerance = LoudnessModel::toleranceDb (depth);
        double g = law.bounds (price).clamp (goal, tolerance); // what was known before, at today's price
        law.pass (price);
        const double aim = rest + balance;
        if (w > 0.0)
        {
            const double deviation = std::max (loudness - usualLoudnessDb(), -std::clamp (in.roomDb, 0.0, LoudnessModel::kMaxRideDb));
            law.push (w * dt, deviation - aim);
            const double change = voicePower > 0.0 ? (dbToPower (g - rest) - 1.0) * power / voicePower : 0.0;
            balance = std::clamp (balance - 4.34 * std::min (change, 4.0) * w * dt / kBalanceSeconds, -kMaxBalanceDb, kMaxBalanceDb);
        }
        law.spring ((LoudnessModel::kSpringVoice * w + LoudnessModel::kSpringPause * (1.0 - w)) * dt, aim);
        g = law.bounds (price).clamp (g, tolerance);
        return std::clamp (g, aim - LoudnessModel::kMaxRideDb, aim + LoudnessModel::kMaxRideDb);
    }

    double fs = 48000.0, ticksPerSample = 1.0 / 480.0, aLoss = 0.0;
    EarLoudness ear;
    SlidingGatedLoudness delivery;
    FrictionLaw law;
    LoudnessMotion motion;
    double gain = 0.0, goal = 0.0, step = 0.0;
    double sones = 0.0, heard = 0.0, settled = 0.0, rest = 0.0;
    double balance = 0.0, voicePower = 0.0, tickPower = 0.0, waiting = 0.0;
    double powerIn = 0.0, powerOut = 0.0, loudness = EarLoudness::kSilenceDb;
    int usableSamples = 0, samples = 0;
    bool lastUsable = false, restKnown = false, placed = false, following = false;
};

} // namespace zygote::dsp

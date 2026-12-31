#include "DSP/Take/TakeSolver.h"

#include "DSP/AVDA/AvdaParameters.h"
#include "DSP/AVDA/DistanceCompensator.h"
#include "DSP/Dynamics/GainComputer.h"
#include "DSP/Loudness/FrictionLaw.h"
#include "DSP/Loudness/LoudnessModel.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace zygote::dsp
{
namespace
{
    constexpr double kDt = LoudnessModel::kTickSeconds;

    /** Dynamic gain of the chain on a level, as its static curves have it (dB). */
    double staticGainDb (const TakeSettings& s, double detectorDb, double distanceDb) noexcept
    {
        const double g = s.amount * (distanceDb - softKneeGainReduction (detectorDb, s.thresholdDb, s.ratio, s.kneeDb));
        if (s.mix >= 1.0)
            return g;
        return amplitudeToDb (s.mix * dbToAmplitude (g) + (1.0 - s.mix));
    }

    /** Variance of the loudness around every tick (LoudnessMotion with the window centred). */
    std::vector<double> centredMotion (const std::vector<double>& loudness)
    {
        std::vector<double> v (loudness.size(), 0.0);
        constexpr int half = LoudnessModel::kMotionTicks / 2;
        const int n = (int) loudness.size();
        for (int t = 0; t < n; ++t)
        {
            double s = 0.0, q = 0.0;
            int c = 0;
            for (int k = std::max (0, t - half); k < std::min (n, t + half); ++k, ++c)
            {
                const double d = std::max (loudness[(std::size_t) k] - loudness[(std::size_t) t], -30.0);
                s += d;
                q += d * d;
            }
            v[(std::size_t) t] = c > 0 ? std::max (0.0, q / c - (s / c) * (s / c)) : 0.0;
        }
        return v;
    }

    /** The friction law over a whole take: evidence (seconds, dB above the aim at 0 dB of gain) and price per tick. */
    std::vector<double> solveLaw (const std::vector<double>& weight, const std::vector<double>& deviation, const std::vector<double>& price)
    {
        const std::size_t n = weight.size();
        std::vector<double> gains (n, 0.0);
        if (n == 0)
            return gains;
        std::vector<FrictionLaw::Bounds> bounds (n);
        FrictionLaw law;
        for (std::size_t t = 0; t < n; ++t)
        {
            law.pass (price[t]);
            if (weight[t] > 0.0)
                law.push (weight[t], deviation[t]);
            bounds[t] = law.bounds (t + 1 < n ? price[t + 1] : price[t]);
        }
        const auto end = law.bounds (1.0e-9);
        const double last = 0.5 * (std::max (end.lower, FrictionLaw::kLowDb) + std::min (end.upper, FrictionLaw::kHighDb));
        // With no evidence at the end the last force is flat: any gain will do, the backward pass brings it into bounds.
        FrictionLaw::solveBackwards (bounds, end.lower <= -FrictionLaw::kNone && end.upper >= FrictionLaw::kNone ? 0.0 : last, gains);
        return gains;
    }

    double percentile (std::vector<double> v, double p)
    {
        if (v.empty())
            return 0.0;
        const auto k = (std::size_t) std::clamp (p * (double) (v.size() - 1), 0.0, (double) (v.size() - 1));
        std::nth_element (v.begin(), v.begin() + (std::ptrdiff_t) k, v.end());
        return v[k];
    }
} // namespace

TakeSettings TakeSettings::from (const AvdaParameters& p) noexcept
{
    TakeSettings s;
    s.amount = p.amount;
    s.thresholdDb = p.thresholdDb;
    s.ratio = p.ratio;
    s.kneeDb = p.kneeDb;
    s.inputGainDb = p.inputGainDb;
    s.outputGainDb = p.outputGainDb;
    s.mix = p.mix;
    s.distance = p.distance;
    s.distanceMaxGainDb = p.distanceMaxGainDb;
    s.distanceGuard = p.distanceGuard;
    s.loudness = p.loudness;
    s.targetLufs = p.loudnessTarget > 0 ? kLoudnessTargetLufs[p.loudnessTarget] : std::numeric_limits<double>::quiet_NaN();
    s.truePeak = p.truePeak;
    s.ceilingDb = p.truePeakCeilingDb;
    return s;
}

double TakeSolver::integratedLufs (std::span<const double> powers)
{
    // 400 ms blocks every 100 ms; a block with ticks that were never read does not count.
    std::vector<double> blocks;
    for (std::size_t a = 0; a + 40 <= powers.size(); a += 10)
    {
        double s = 0.0;
        bool complete = true;
        for (std::size_t k = a; k < a + 40 && complete; ++k)
        {
            complete = powers[k] >= 0.0;
            s += powers[k];
        }
        if (complete && -0.691 + 10.0 * std::log10 (std::max (s / 40.0, 1.0e-20)) >= -70.0)
            blocks.push_back (s / 40.0);
    }
    auto mean = [] (const std::vector<double>& v) {
        double s = 0.0;
        for (double x : v)
            s += x;
        return s / (double) v.size();
    };
    if (blocks.empty())
        return std::numeric_limits<double>::quiet_NaN();
    const double gate = 0.1 * mean (blocks);
    std::erase_if (blocks, [gate] (double x) { return x < gate; });
    return blocks.empty() ? std::numeric_limits<double>::quiet_NaN() : -0.691 + 10.0 * std::log10 (mean (blocks));
}

//==================================================================================================
std::unique_ptr<TakePlan> TakeSolver::solve (std::span<const TakeFrame> frames, std::int64_t firstTick, int samplesPerTick,
                                             std::span<const TakeSettings> readings, std::span<const std::uint8_t> settingsIndex,
                                             const TakeSettings& now)
{
    auto plan = std::make_unique<TakePlan>();
    const std::size_t n = frames.size();
    plan->firstTick = firstTick;
    plan->samplesPerTick = samplesPerTick;
    plan->known.assign (n, 0);
    plan->inputDb.assign (n, -120.0f);
    if (n == 0 || readings.empty())
        return plan;
    auto readWith = [&] (std::size_t t) -> const TakeSettings& {
        return readings[std::min<std::size_t> (t < settingsIndex.size() ? settingsIndex[t] : 0, readings.size() - 1)];
    };
    for (std::size_t t = 0; t < n; ++t)
    {
        plan->known[t] = frames[t].hasInput ? 1 : 0;
        plan->inputDb[t] = frames[t].in.inputDb;
    }

    // How well a movement would be heard at every tick, from the loudness in front of the delivery gain. Where nothing
    // was read a movement costs nothing.
    std::vector<double> loud (n, -120.0);
    for (std::size_t t = 0; t < n; ++t)
        if (frames[t].hasOutput)
            loud[t] = frames[t].out.loudnessDb;
    const auto motion = centredMotion (loud);
    // What may be judged: what the engine took for voice, and whatever has a pitch (a soft phrase after a loud one is a
    // "breath" to the engine for its first half second; breaths have no pitch).
    auto isVoice = [&] (std::size_t t) { return frames[t].in.usable || std::isfinite (frames[t].in.semitones); };
    auto usualOf = [&] (const std::vector<double>& l) {
        double usual = -200.0, top = -200.0;
        for (std::size_t t = 0; t < n; ++t)
            if (frames[t].hasOutput && isVoice (t))
                top = std::max (top, l[t]);
        if (top < -100.0)
            return usual;
        usual = top - 8.0;
        for (int pass = 0; pass < 6; ++pass)
        {
            double s = 0.0, w = 0.0;
            for (std::size_t t = 0; t < n; ++t)
                if (frames[t].hasOutput && isVoice (t))
                {
                    const double p = LoudnessModel::presence (usual - l[t]);
                    s += p * LoudnessModel::toSones (l[t]);
                    w += p;
                }
            if (w > 0.0)
                usual = LoudnessModel::fromSones (s / w);
        }
        return usual;
    };
    const double usualRead = usualOf (loud);
    std::vector<double> audibility (n, 0.0);
    for (std::size_t t = 0; t < n; ++t)
        if (frames[t].hasOutput)
            audibility[t] = LoudnessModel::audibility (usualRead - loud[t], motion[t]);

    // Background of the take: the lower quarter of what the engine measured (its first seconds read too high).
    std::vector<double> noises;
    for (const auto& f : frames)
        if (f.hasInput && f.in.voiceKnown)
            noises.push_back (f.in.noiseDb);
    const double noiseDb = noises.empty() ? -110.0 : percentile (noises, 0.25);

    // ---- distance (section 19.2) ----------------------------------------------------------------
    std::vector<double> distance (n, 0.0);
    using DC = DistanceCompensator;
    std::vector<double> share (n, 0.0), level (n, 0.0);
    double voiceSeconds = 0.0;
    for (std::size_t t = 0; t < n; ++t)
        if (frames[t].hasInput && frames[t].in.share >= 0.25f && frames[t].in.levelDb > -100.0f)
        {
            share[t] = frames[t].in.share * kDt;
            voiceSeconds += share[t];
        }
    if (now.distance > 0.0 && voiceSeconds >= DC::kWarmupS)
    {
        std::vector<double> price (n);
        for (std::size_t t = 0; t < n; ++t)
            price[t] = std::max (kPriceDistance * audibility[t], 1.0e-6);
        std::vector<double> near (n, 1.0), passage (n, 0.0), deviation (n, 0.0);
        std::vector<double> levels;
        for (std::size_t t = 0; t < n; ++t)
            if (share[t] > 0.0)
                levels.push_back (frames[t].in.levelDb);
        double reference = percentile (levels, 0.75), pitchRef = 0.0, slope = 0.0;
        const bool pinned = std::isfinite (now.pinnedLevelDb);
        for (int pass = 0; pass < 3; ++pass)
        {
            // Melody: how the level follows the pitch, near the reference (the ridge regression of the live engine).
            double w = 0.0, mp = 0.0, ml = 0.0;
            for (std::size_t t = 0; t < n; ++t)
                if (share[t] > 0.0 && std::isfinite (frames[t].in.semitones))
                {
                    const double k = share[t] * near[t];
                    w += k;
                    mp += k * frames[t].in.semitones;
                    ml += k * frames[t].in.levelDb;
                }
            slope = 0.0;
            if (w >= DC::kSlowWarmupS)
            {
                mp /= w;
                ml /= w;
                double cpp = 0.0, cpl = 0.0;
                for (std::size_t t = 0; t < n; ++t)
                    if (share[t] > 0.0 && std::isfinite (frames[t].in.semitones))
                    {
                        const double k = share[t] * near[t] / w, dp = frames[t].in.semitones - mp;
                        cpp += k * dp * dp;
                        cpl += k * dp * (frames[t].in.levelDb - ml);
                    }
                slope = std::clamp ((cpl + DC::kMelodyPriorWeight * DC::kMelodyPriorSlope) / (cpp + DC::kMelodyPriorWeight), 0.0, DC::kMelodyMaxSlope);
                pitchRef = mp;
            }
            double semitones = pitchRef;
            for (std::size_t t = 0; t < n; ++t)
                if (share[t] > 0.0)
                {
                    if (std::isfinite (frames[t].in.semitones))
                        semitones = frames[t].in.semitones;
                    level[t] = frames[t].in.levelDb - slope * std::clamp (semitones - pitchRef, -DC::kMelodyMaxInterval, DC::kMelodyMaxInterval);
                    deviation[t] = level[t] - reference;
                }
            // Passages of one level: the friction law on the level itself.
            const auto g = solveLaw (share, deviation, price);
            for (std::size_t t = 0; t < n; ++t)
                passage[t] = reference - g[t];
            // Reference: the mean of the passages that are not clearly below it.
            if (pinned)
            {
                reference = now.pinnedLevelDb;
                if (std::isfinite (now.pinnedSemitones))
                    reference += slope * std::clamp (pitchRef - now.pinnedSemitones, -DC::kMelodyMaxInterval, DC::kMelodyMaxInterval);
            }
            else
            {
                for (int k = 0; k < 12; ++k)
                {
                    double s = 0.0, sw = 0.0;
                    for (std::size_t t = 0; t < n; ++t)
                        if (share[t] > 0.0)
                        {
                            const double u = share[t] * (1.0 - smoothstep (reference - passage[t], DC::kHoldLowDb, DC::kHoldHighDb));
                            s += u * passage[t];
                            sw += u;
                        }
                    if (sw > 0.0)
                        reference = s / sw;
                }
            }
            for (std::size_t t = 0; t < n; ++t)
                near[t] = 1.0 - smoothstep (reference - passage[t], DC::kHoldLowDb, DC::kHoldHighDb);
        }

        // Tone: every vowel against its own usual tone near the reference (section 12.8).
        std::array<double, FormantTracker::kCells> cellSum {}, cellTime {};
        double tiltSum = 0.0, tiltTime = 0.0;
        for (std::size_t t = 0; t < n; ++t)
        {
            const double k = share[t] * near[t];
            tiltSum += k * frames[t].in.tiltDb;
            tiltTime += k;
            if (const int c = frames[t].in.vowel; k > 0.0 && c >= 0 && c < FormantTracker::kCells)
            {
                cellSum[(std::size_t) c] += k * frames[t].in.tiltDb;
                cellTime[(std::size_t) c] += k;
            }
        }
        const double usualTilt = tiltTime > 0.0 ? tiltSum / tiltTime : 0.0;
        auto tiltOf = [&] (std::size_t t) {
            const int c = frames[t].in.vowel;
            const bool heard = c >= 0 && c < FormantTracker::kCells && cellTime[(std::size_t) c] >= DC::kCellWarmupS;
            return frames[t].in.tiltDb - (heard ? cellSum[(std::size_t) c] / cellTime[(std::size_t) c] : usualTilt);
        };
        const double tiltRef = std::isfinite (now.pinnedTiltDb) ? now.pinnedTiltDb - usualTilt : 0.0;

        // One decision per passage: how far below the reference, and how much of it the tone explains by less effort.
        for (std::size_t a = 0; a < n;)
        {
            std::size_t b = a + 1;
            while (b < n && std::abs (passage[b] - passage[b - 1]) < 0.05)
                ++b;
            double time = 0.0, tilt = 0.0;
            for (std::size_t t = a; t < b; ++t)
                if (share[t] > 0.0)
                {
                    time += share[t];
                    tilt += share[t] * tiltOf (t);
                }
            // Less than three seconds of vowels say little about the tone: the passages next to this one are listened to as
            // well, as far as they stay at about the same level.
            double moreTime = time, moreTilt = tilt;
            bool left = true, right = true;
            for (std::size_t reach = 1; moreTime < kToneSeconds && (left || right) && reach < 1200; ++reach)
                for (const bool back : { true, false })
                {
                    bool& open = back ? left : right;
                    const std::size_t t = back ? (a >= reach ? a - reach : n) : b + reach - 1;
                    if (! open || t >= n)
                    {
                        open = false;
                        continue;
                    }
                    if (share[t] <= 0.0)
                        continue;
                    if (std::abs (passage[t] - passage[a]) >= 3.0)
                    {
                        open = false;
                        continue;
                    }
                    moreTime += share[t];
                    moreTilt += share[t] * tiltOf (t);
                }
            const double deficit = std::max (0.0, reference - passage[a]);
            const double darker = moreTime > 0.0 ? tiltRef - moreTilt / moreTime : 0.0;
            const double effort = smoothstep (darker / (DC::kTiltSlope * std::max (deficit, 3.0)), 0.3, 0.8) * smoothstep (deficit, 1.0, 3.0);
            const double kept = 1.0 - std::min (1.0, DC::kProtection * clamp01 (now.distanceGuard) * effort);
            const double room = std::max (0.0, std::min (passage[a] - noiseDb - DC::kVoiceAboveFloorDb, reference - noiseDb - DC::kLiftedFloorBelowRefDb));
            const double gain = std::clamp (clamp01 (now.distance) * kept * deficit * smoothstep (deficit, 3.0, 8.0), 0.0,
                                            std::min (std::max (now.distanceMaxGainDb, 0.0), room));
            for (std::size_t t = a; t < b; ++t)
                distance[t] = gain;
            a = b;
        }
        FrictionLaw::relax (distance, 0.5);
        for (auto& g : distance)
            g = std::max (g, 0.0);
        plan->hasDistance = true;
    }
    plan->distanceDb.resize (n);
    for (std::size_t t = 0; t < n; ++t)
        plan->distanceDb[t] = (float) distance[t];

    // ---- delivery (section 19.3) ------------------------------------------------------------------
    const bool smart = now.loudness * now.amount > 0.0, targeted = std::isfinite (now.targetLufs);
    if (smart || targeted)
    {
        // The signal in front of the delivery gain, with the settings and the distance gain of now.
        std::vector<double> power (n, -1.0), peak (n, -120.0);
        for (std::size_t t = 0; t < n; ++t)
        {
            if (! frames[t].hasOutput)
                continue;
            const auto& was = readWith (t);
            const auto& f = frames[t];
            double change = now.inputGainDb - was.inputGainDb;
            if (f.hasInput)
            {
                const double d = change + distance[t] - f.in.distanceDb;
                change += staticGainDb (now, f.in.detectorDb + d, distance[t]) - staticGainDb (was, f.in.detectorDb, f.in.distanceDb);
            }
            loud[t] = f.out.loudnessDb + change;
            power[t] = f.out.powerDb > -119.0f ? dbToPower (f.out.powerDb + change) : 0.0;
            peak[t] = f.out.peakDb + change;
        }
        const double usual = usualOf (loud);
        std::vector<double> ride (n, 0.0);
        if (smart && usual > -100.0)
        {
            const auto moved = centredMotion (loud);
            std::vector<double> weight (n, 0.0), deviation (n, 0.0), price (n, 1.0e-6);
            for (std::size_t t = 0; t < n; ++t)
            {
                if (! frames[t].hasOutput)
                    continue;
                price[t] = LoudnessModel::kPriceTake * LoudnessModel::audibility (usual - loud[t], moved[t]);
                if (! isVoice (t))
                    continue;
                weight[t] = LoudnessModel::presence (usual - loud[t]) * kDt;
                const double room = frames[t].in.voiceKnown ? frames[t].in.voiceDb + 4.0 - noiseDb - 15.0 : LoudnessModel::kMaxRideDb;
                deviation[t] = std::max (loud[t] - usual, -std::clamp (room, 0.0, LoudnessModel::kMaxRideDb));
            }
            ride = solveLaw (weight, deviation, price);
            for (auto& g : ride) // LOUDNESS: the share of every difference that is taken away
                g = clamp01 (now.loudness * now.amount) * std::clamp (g, -LoudnessModel::kMaxRideDb, LoudnessModel::kMaxRideDb);
        }

        // One constant for the whole: found through the limiter, whose reduction rises at once and falls with 80 ms.
        const double before = integratedLufs (power);
        double rest = 0.0;
        if (std::isfinite (before))
        {
            const double aim = targeted ? now.targetLufs - now.outputGainDb : before;
            const double release = std::exp (-kDt / 0.080);
            std::vector<double> delivered (n, -1.0);
            auto loudnessWith = [&] (double constant) {
                double reduction = 0.0;
                for (std::size_t t = 0; t < n; ++t)
                {
                    if (power[t] < 0.0)
                    {
                        delivered[t] = -1.0;
                        continue;
                    }
                    const double g = ride[t] + constant;
                    const double over = now.truePeak ? peak[t] + g + now.outputGainDb + 0.3 - now.ceilingDb : 0.0;
                    reduction = std::max ({ 0.0, over, reduction * release });
                    delivered[t] = power[t] * dbToPower (g - reduction);
                }
                return integratedLufs (delivered);
            };
            double lo = aim - before - 14.0, hi = aim - before + 14.0;
            for (int k = 0; k < 24; ++k)
            {
                const double mid = 0.5 * (lo + hi);
                (loudnessWith (mid) < aim ? lo : hi) = mid;
            }
            rest = std::clamp (0.5 * (lo + hi), aim - before - 4.0, aim - before + 6.0); // the limiter may not be asked for everything
            rest = std::clamp (rest, -24.0, 24.0);
        }
        plan->deliveryDb.resize (n);
        for (std::size_t t = 0; t < n; ++t)
            plan->deliveryDb[t] = (float) (ride[t] + rest);
        plan->hasDelivery = std::isfinite (before);
        plan->usualLoudnessDb = usual;
        plan->restDb = rest;
    }

    // ---- where the engine starts from (section 19.4): what it had learnt a little later, windows centred ------------
    plan->seeds.resize ((n + TakePlan::kSeedEvery - 1) / TakePlan::kSeedEvery);
    for (std::size_t k = 0; k < plan->seeds.size(); ++k)
    {
        const std::size_t t = k * TakePlan::kSeedEvery;
        auto later = [&] (std::size_t ticks) -> const TakeInputFrame* {
            for (std::size_t s = std::min (t + ticks, n - 1);; --s)
            {
                if (frames[s].hasInput)
                    return &frames[s].in;
                if (s <= t)
                    return nullptr;
            }
        };
        auto& seed = plan->seeds[k];
        if (const auto* f = later (400))
        {
            seed.floorDb = f->floorDb;
            seed.valid = true;
        }
        if (const auto* f = later (100))
        {
            seed.phraseDb = f->phraseDb;
            seed.phraseBodyDb = f->phraseBodyDb;
            seed.voiceDb = f->voiceDb;
            seed.voiceKnown = f->voiceKnown;
        }
        if (const auto* f = later (250))
        {
            seed.syllableDb = f->syllableDb;
            seed.syllableSpreadDb = f->syllableSpreadDb;
            seed.syllableKnown = f->syllableKnown;
        }
    }
    return plan;
}

} // namespace zygote::dsp

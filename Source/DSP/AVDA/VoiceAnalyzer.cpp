#include "DSP/AVDA/VoiceAnalyzer.h"

#include <cstdio>

namespace zygote::dsp
{
double VoiceStats::percentile (const std::array<std::uint32_t, kBins>& h, double p) noexcept
{
    std::uint64_t total = 0;
    for (auto v : h)
        total += v;
    if (total == 0)
        return kFloorDb;
    const double target = clamp01 (p) * (double) total;
    std::uint64_t acc = 0;
    for (int i = 0; i < kBins; ++i)
    {
        acc += h[(std::size_t) i];
        if ((double) acc >= target)
            return kMinDb + (i + 0.5) * kBinDb;
    }
    return kMinDb + (kBins - 0.5) * kBinDb;
}

//==================================================================================================
void VoiceAnalyzer::prepare (double sampleRate, int controlInterval) noexcept
{
    working = {};
    working.tickSeconds = controlInterval / sampleRate;
    ticksPerPublish = std::max (1, (int) (0.25 * sampleRate / controlInterval));
    reset();
}

void VoiceAnalyzer::reset() noexcept
{
    const double tick = working.tickSeconds;
    working = {};
    working.tickSeconds = tick;
    ticksSincePublish = 0;
    plosiveArmed = true;
    publish();
}

void VoiceAnalyzer::update (const Tick& t) noexcept
{
    working.floorDbLast = t.floorDb;
    if (t.active)
    {
        ++working.activeTicks;
        ++working.levelHistogram[(std::size_t) VoiceStats::binOf (t.levelerDb)];
        ++working.phraseHistogram[(std::size_t) VoiceStats::binOf (t.phraseDb)];
        if (t.confSibilance > 0.5)
        {
            ++working.sibilantTicks;
            working.sibilanceExcessSum += t.sibilanceDb - t.phraseBodyDb;
        }
        if (t.articulationOnset)
            ++working.articulationOnsets;
        working.vlfPowerSum += t.vlfPower;
        working.bodyPowerSum += t.bodyPower;
        working.hiPowerSum += t.hiPower;
        if (t.distanceDeficitDb > 4.0 && t.distanceEffort < 0.3)
            ++working.distanceLikeTicks;
    }
    if (t.syllableFinished)
    {
        ++working.syllables;
        ++working.syllableSpreadHistogram[(std::size_t) std::clamp ((int) (t.syllableSpreadDb / VoiceStats::kSpreadBinDb), 0,
                                                                     VoiceStats::kSpreadBins - 1)];
    }
    if (plosiveArmed && t.confPlosive > 0.5)
    {
        ++working.plosiveOnsets;
        plosiveArmed = false;
    }
    else if (! plosiveArmed && t.confPlosive < 0.2)
    {
        plosiveArmed = true;
    }
    if (++ticksSincePublish >= ticksPerPublish)
    {
        ticksSincePublish = 0;
        publish();
    }
}

void VoiceAnalyzer::publish() noexcept
{
    buffers[(std::size_t) backIndex] = working;
    backIndex = middle.exchange (backIndex | kFresh, std::memory_order_acq_rel) & kIndexMask;
}

void VoiceAnalyzer::readSnapshot (VoiceStats& out) noexcept
{
    if (middle.load (std::memory_order_acquire) & kFresh)
        frontIndex = middle.exchange (frontIndex, std::memory_order_acq_rel) & kIndexMask;
    out = buffers[(std::size_t) frontIndex];
}

//==================================================================================================
static constexpr std::uint32_t kMinSyllables = 30; // syllables before the spread is trusted

Recommendation recommendSettings (const VoiceStats& s, AvdaMode mode) noexcept
{
    Recommendation r;
    r.parameters = modeDefaults (mode);
    auto& p = r.parameters;

    const double seconds = s.activeSeconds();
    r.confidence = clamp01 (seconds / 20.0); // 20 s of active voice for full confidence
    if (s.activeTicks < 10)
    {
        r.summary = "Listening: not enough voice analysed yet.";
        return r;
    }

    const double p10 = s.levelPercentile (0.10), p50 = s.levelPercentile (0.50), p90 = s.levelPercentile (0.90),
                 p95 = s.levelPercentile (0.95);
    r.medianLevelDb = p50;
    r.dynamicRangeDb = p95 - p10;
    r.phraseRangeDb = s.phrasePercentile (0.90) - s.phrasePercentile (0.10);
    r.snrDb = p50 - s.floorDbLast;
    r.sibilantShare = (double) s.sibilantTicks / (double) s.activeTicks;
    const double minutes = std::max (seconds / 60.0, 1.0e-6);
    r.plosivesPerMinute = s.plosiveOnsets / minutes;
    r.onsetsPerSecond = s.articulationOnsets / std::max (seconds, 1.0e-6);
    r.lowFrequencyRatioDb = 10.0 * std::log10 (std::max (s.vlfPowerSum, 1e-20) / std::max (s.bodyPowerSum, 1e-20));

    // Ratio from the dynamic range of the active voice (wider range -> firmer ratio), bounded per
    // mode around its suggested value. [design choice, docs/DSP_MATHEMATICS.md section 9]
    const double base = p.ratio;
    const double ratioScale = std::clamp (1.0 + (r.dynamicRangeDb - 16.0) / 24.0, 0.7, 1.5);
    p.ratio = std::clamp (base * ratioScale, 1.2, 10.0);

    // Threshold so that the 90th-percentile level receives the mode's target reduction.
    double targetGr = 5.0;
    switch (mode)
    {
        case AvdaMode::Natural:     targetGr = 3.0; break;
        case AvdaMode::Studio:      targetGr = 5.0; break;
        case AvdaMode::Intimate:    targetGr = 5.0; break;
        case AvdaMode::Broadcast:   targetGr = 8.0; break;
        case AvdaMode::Singing:     targetGr = 4.0; break;
        case AvdaMode::PowerVocal:  targetGr = 9.0; break;
        case AvdaMode::Transparent: targetGr = 4.0; break;
        case AvdaMode::Count:       break;
    }
    const double slope = 1.0 - 1.0 / p.ratio;
    p.thresholdDb = std::clamp (p90 - targetGr / std::max (slope, 0.05), -60.0, -6.0);

    // Sibilance: de-ess depth follows how often and how far sibilance exceeds the vowel level.
    if (s.sibilantTicks > 0 && mode != AvdaMode::Transparent)
    {
        const double meanExcess = s.sibilanceExcessSum / (double) s.sibilantTicks;
        const double activity = clamp01 (r.sibilantShare / 0.15);
        p.deEssDb = std::clamp ((meanExcess + 3.0) * activity, 0.0, 8.0);
        if (r.sibilantShare > 0.10)
            p.sibilance = std::max (p.sibilance, 0.9);
    }

    // Plosives: stronger protection when pops are frequent.
    if (mode != AvdaMode::Transparent)
    {
        if (r.plosivesPerMinute > 4.0)
        {
            p.plosive = 1.0;
            p.plosiveCutDb = std::max (p.plosiveCutDb, 12.0);
        }
        else if (r.plosivesPerMinute > 1.0)
        {
            p.plosive = std::max (p.plosive, 0.85);
            p.plosiveCutDb = std::max (p.plosiveCutDb, 9.0);
        }
    }

    // Proximity / rumble: raise the sidechain HPF when very low frequencies dominate.
    if (r.lowFrequencyRatioDb > -6.0)
        p.sidechainHpfHz = 120.0;

    // Syllable and distance engines (v0.4, docs/DSP_MATHEMATICS.md section 9.2). Syllable: from the
    // median syllable spread, 0.15 per dB above 3 dB (an even read voice), at most 0.6. Distance: on when
    // more than 5 % of the active voice reads as distance (deficit > 4 dB without effort evidence),
    // 0.4 at 5 % rising to 0.8 at 25 %. Transparent mode stays as it is.
    if (s.syllables >= kMinSyllables)
    {
        std::uint32_t seen = 0;
        const std::uint32_t half = s.syllables / 2;
        int b = 0;
        for (; b < VoiceStats::kSpreadBins; ++b)
            if ((seen += s.syllableSpreadHistogram[(std::size_t) b]) > half)
                break;
        r.syllableSpreadDb = ((double) b + 0.5) * VoiceStats::kSpreadBinDb;
        if (mode != AvdaMode::Transparent)
            p.syllable = std::clamp (p.syllable + 0.15 * (r.syllableSpreadDb - 3.0), 0.0, std::max (p.syllable, 0.6));
    }
    r.distanceShare = (double) s.distanceLikeTicks / (double) s.activeTicks;
    if (mode != AvdaMode::Transparent && r.distanceShare > 0.05)
        p.distance = std::max (p.distance, std::clamp (0.4 + 2.0 * (r.distanceShare - 0.05), 0.4, 0.8));

    // Lift only when phrases vary and the noise floor leaves room (SNR margin as in section 4.2).
    if (r.phraseRangeDb > 6.0 && r.snrDb > 35.0 && mode != AvdaMode::Transparent)
        p.liftDb = std::clamp ((r.phraseRangeDb - 4.0) * 0.5, 0.0, 6.0);
    else
        p.liftDb = std::min (p.liftDb, std::max (0.0, (r.snrDb - 30.0) * 0.5));

    char text[256];
    std::snprintf (text, sizeof (text), "Median %.1f dB, range %.1f dB, phrase range %.1f dB, SNR %.0f dB, sibilance %.0f %%, pops %.1f/min, "
                   "syllable spread %.1f dB, distance %.0f %%",
                   r.medianLevelDb, r.dynamicRangeDb, r.phraseRangeDb, r.snrDb, 100.0 * r.sibilantShare, r.plosivesPerMinute,
                   r.syllableSpreadDb, 100.0 * r.distanceShare);
    r.summary = text;
    return r;
}

} // namespace zygote::dsp

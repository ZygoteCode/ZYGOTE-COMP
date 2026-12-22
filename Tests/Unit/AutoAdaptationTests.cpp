// Automatic vocal adaptation (docs/DSP_MATHEMATICS.md section 9).
#include "DSP/AVDA/VoiceAnalyzer.h"
#include "DSP/Dynamics/GainComputer.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

using namespace zygote::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
/** Statistics of a voice whose active level is uniform in [lo, hi] dB for `seconds`. */
VoiceStats uniformVoice (double lo, double hi, double seconds, double floorDb = -75.0)
{
    VoiceStats s;
    s.tickSeconds = 16.0 / 48000.0;
    const auto ticks = (std::uint32_t) (seconds / s.tickSeconds);
    for (std::uint32_t i = 0; i < ticks; ++i)
    {
        const double level = lo + (hi - lo) * (i % 1000) / 999.0;
        ++s.levelHistogram[(std::size_t) VoiceStats::binOf (level)];
        ++s.phraseHistogram[(std::size_t) VoiceStats::binOf (0.5 * (lo + hi))];
    }
    s.activeTicks = ticks;
    s.floorDbLast = floorDb;
    s.bodyPowerSum = 1.0;
    s.vlfPowerSum = 0.01;
    return s;
}
} // namespace

TEST_CASE ("Recommendation waits for enough voice", "[auto]")
{
    const VoiceStats empty;
    const auto r = recommendSettings (empty, AvdaMode::Studio);
    REQUIRE (r.confidence == 0.0);
    REQUIRE (r.parameters.thresholdDb == modeDefaults (AvdaMode::Studio).thresholdDb);

    REQUIRE_THAT (recommendSettings (uniformVoice (-34, -18, 5.0), AvdaMode::Studio).confidence, WithinAbs (0.25, 0.01));
    REQUIRE (recommendSettings (uniformVoice (-34, -18, 40.0), AvdaMode::Studio).confidence == 1.0);
}

TEST_CASE ("Recommended threshold gives the mode's target reduction at the 90th percentile", "[auto]")
{
    const auto s = uniformVoice (-34, -18, 30.0);
    const auto r = recommendSettings (s, AvdaMode::Studio);
    const double p90 = s.levelPercentile (0.90);
    const double gr = softKneeGainReduction (p90, r.parameters.thresholdDb, r.parameters.ratio, r.parameters.kneeDb);
    REQUIRE_THAT (gr, WithinAbs (5.0, 0.05)); // Studio target
    const auto rb = recommendSettings (s, AvdaMode::Broadcast);
    REQUIRE (rb.parameters.thresholdDb < r.parameters.thresholdDb); // firmer mode, lower threshold
}

TEST_CASE ("Wider dynamic range leads to a firmer ratio", "[auto]")
{
    const auto narrow = recommendSettings (uniformVoice (-26, -18, 30.0), AvdaMode::Studio);
    const auto wide = recommendSettings (uniformVoice (-46, -14, 30.0), AvdaMode::Studio);
    REQUIRE (wide.parameters.ratio > narrow.parameters.ratio);
    REQUIRE (wide.dynamicRangeDb > narrow.dynamicRangeDb);
}

TEST_CASE ("Sibilance and plosive statistics drive the protections", "[auto]")
{
    auto s = uniformVoice (-34, -18, 30.0);
    const auto plain = recommendSettings (s, AvdaMode::Studio);

    s.sibilantTicks = s.activeTicks / 5; // 20 % of active time
    s.sibilanceExcessSum = 3.0 * s.sibilantTicks;
    s.plosiveOnsets = 3; // 6 per minute over 30 s
    const auto r = recommendSettings (s, AvdaMode::Studio);
    REQUIRE (r.parameters.deEssDb > plain.parameters.deEssDb);
    REQUIRE (r.parameters.sibilance >= 0.9);
    REQUIRE (r.parameters.plosiveCutDb >= 12.0);
    REQUIRE (r.parameters.plosive == 1.0);
    REQUIRE_THAT (r.plosivesPerMinute, WithinAbs (6.0, 0.1));
}

TEST_CASE ("Lift is withheld when the noise floor leaves no room", "[auto]")
{
    auto clean = uniformVoice (-40, -18, 30.0, -80.0);
    clean.phraseHistogram = {};
    for (int i = 0; i < 1000; ++i) // phrase levels spread over 12 dB
        ++clean.phraseHistogram[(std::size_t) VoiceStats::binOf (-34.0 + 12.0 * i / 999.0)];
    auto noisy = clean;
    noisy.floorDbLast = -40.0;
    REQUIRE (recommendSettings (clean, AvdaMode::Intimate).parameters.liftDb > 0.0);
    REQUIRE (recommendSettings (noisy, AvdaMode::Intimate).parameters.liftDb == 0.0);
}

TEST_CASE ("Recommendations are deterministic", "[auto]")
{
    const auto s = uniformVoice (-38, -16, 25.0);
    const auto a = recommendSettings (s, AvdaMode::Singing);
    const auto b = recommendSettings (s, AvdaMode::Singing);
    REQUIRE (a.parameters.thresholdDb == b.parameters.thresholdDb);
    REQUIRE (a.parameters.ratio == b.parameters.ratio);
    REQUIRE (a.summary == b.summary);
}

TEST_CASE ("Voice analyzer counts only active ticks and publishes snapshots", "[auto]")
{
    VoiceAnalyzer an;
    an.prepare (48000.0, 16);
    VoiceAnalyzer::Tick t {};
    t.levelerDb = -20.0;
    t.phraseDb = -22.0;
    t.floorDb = -70.0;
    t.bodyPower = 1.0;
    for (int i = 0; i < 2000; ++i)
    {
        t.active = (i % 2) == 0;
        an.update (t);
    }
    VoiceStats snap;
    an.readSnapshot (snap);
    // 2000 ticks with a publish every 750 ticks at 48 kHz: the snapshot holds the first 1500.
    REQUIRE (snap.activeTicks == 750);
    REQUIRE (snap.levelHistogram[(std::size_t) VoiceStats::binOf (-20.0)] == 750);
    REQUIRE_THAT (snap.levelPercentile (0.5), WithinAbs (-20.0, 0.5));
}

TEST_CASE ("AUTO sets Syllable from the syllable spread and Distance from distance-like drops", "[auto][v0.4]")
{
    auto withSyllables = [] (double spreadDb, std::uint32_t count) {
        auto s = uniformVoice (-40.0, -20.0, 30.0);
        s.syllables = count;
        s.syllableSpreadHistogram[(std::size_t) (spreadDb / VoiceStats::kSpreadBinDb)] = count;
        return s;
    };
    const auto base = modeDefaults (AvdaMode::Studio);
    // An even voice (2 dB) needs no syllable leveling, an uneven one (6 dB) gets more.
    REQUIRE (recommendSettings (withSyllables (2.0, 200), AvdaMode::Studio).parameters.syllable <= base.syllable);
    const auto uneven = recommendSettings (withSyllables (6.0, 200), AvdaMode::Studio);
    REQUIRE_THAT (uneven.syllableSpreadDb, WithinAbs (6.125, 1.0e-9));
    REQUIRE_THAT (uneven.parameters.syllable, WithinAbs (std::min (0.6, base.syllable + 0.15 * (6.125 - 3.0)), 1.0e-9));
    // Too few syllables: the spread is not trusted.
    REQUIRE (recommendSettings (withSyllables (6.0, 10), AvdaMode::Studio).parameters.syllable == base.syllable);
    // Transparent stays as it is.
    REQUIRE (recommendSettings (withSyllables (6.0, 200), AvdaMode::Transparent).parameters.syllable
             == modeDefaults (AvdaMode::Transparent).syllable);

    auto s = uniformVoice (-40.0, -20.0, 30.0);
    REQUIRE (recommendSettings (s, AvdaMode::Studio).parameters.distance == base.distance); // no drops: unchanged
    s.distanceLikeTicks = s.activeTicks / 5;                                                   // 20 % of the voice
    const auto moving = recommendSettings (s, AvdaMode::Studio);
    REQUIRE_THAT (moving.distanceShare, WithinAbs (0.2, 1.0e-3));
    REQUIRE_THAT (moving.parameters.distance, WithinAbs (0.7, 1.0e-3));
}

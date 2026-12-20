// AVDA processor and engines (docs/DSP_MATHEMATICS.md sections 3-6).
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/AVDA/LevelingEngine.h"
#include "DSP/AVDA/PhraseMemory.h"
#include "Support/AllocationCounter.h"
#include "Support/TestSignals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

using namespace zygote::dsp;
using namespace zygote::test;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;

Signal noise (std::size_t n, unsigned seed, double rmsDb)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> d (0.0, dbAmp (rmsDb));
    Signal s (n);
    for (auto& v : s)
        v = (float) d (rng);
    return s;
}

/** Speech-like test material: vowels, a pop, a sibilant, pauses with noise floor. */
Signal speechLike (unsigned seed)
{
    auto s = concat ({ silence (kFs, 0.2), vowel (kFs, 0.6, 140.0, -10.0, 5.5, 0.01, 0.2), silence (kFs, 0.3),
                       vowel (kFs, 0.4, 180.0, -18.0), silence (kFs, 0.4), vowel (kFs, 0.8, 160.0, -6.0) });
    mixInto (s, pop (kFs, 0.08, 40.0, -6.0, 0.02), (std::size_t) (1.45 * kFs));
    mixInto (s, bandNoise (kFs, 0.12, 6500.0, 1.0, -22.0, seed), (std::size_t) (2.1 * kFs));
    const auto floorNoise = noise (s.size(), seed + 1, -66.0);
    for (std::size_t i = 0; i < s.size(); ++i)
        s[i] += floorNoise[i];
    return s;
}

struct Rendered
{
    std::vector<Signal> out;
    std::vector<float> tel;
};

Rendered renderAvda (const std::vector<Signal>& in, const AvdaParameters& p, int blockSize, unsigned randomSeed = 0,
                     double fs = kFs)
{
    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (fs, 4096, (int) in.size());
    Rendered r { in, std::vector<float> (in[0].size() * kTelNumColumns) };
    std::mt19937 rng (randomSeed);
    std::uniform_int_distribution<int> dist (1, 3000);
    const int total = (int) in[0].size();
    for (int offset = 0; offset < total;)
    {
        const int len = std::min (total - offset, randomSeed != 0 ? dist (rng) : blockSize);
        float* ptrs[2] = { r.out[0].data() + offset, in.size() > 1 ? r.out[1].data() + offset : nullptr };
        proc.process (ptrs, (int) in.size(), len, r.tel.data() + (std::size_t) offset * kTelNumColumns);
        offset += len;
    }
    return r;
}

float tel (const Rendered& r, std::size_t n, int column) { return r.tel[n * kTelNumColumns + (std::size_t) column]; }
} // namespace

//==================================================================================================
TEST_CASE ("AVDA is bit-transparent with Amount = 0", "[avda][transparency]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Studio);
    p.amount = 0.0;
    p.deEssDb = 6.0;
    p.plosiveCutDb = 9.0;
    p.liftDb = 6.0;
    const auto in = speechLike (1);
    const auto r = renderAvda ({ in, in }, p, 512);
    REQUIRE (r.out[0] == in);
    REQUIRE (r.out[1] == in);
}

TEST_CASE ("AVDA bypass is bit-transparent once the crossfade has completed", "[avda][transparency]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Broadcast);
    p.bypass = true;
    const auto in = speechLike (2);
    const auto r = renderAvda ({ in }, p, 256);
    REQUIRE (r.out[0] == in);
}

TEST_CASE ("AVDA reports and delivers zero latency", "[avda]")
{
    AvdaProcessor proc;
    AvdaParameters p = modeDefaults (AvdaMode::Studio);
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    REQUIRE (proc.getLatencySamples() == 0);

    Signal x (4800, 0.0f);
    x[1000] = 0.25f; // well below the threshold: no gain reduction
    auto y = x;
    float* ptr[1] = { y.data() };
    proc.process (ptr, 1, (int) y.size());
    const auto peakIdx = std::distance (y.begin(), std::max_element (y.begin(), y.end(), [] (float a, float b) { return std::abs (a) < std::abs (b); }));
    REQUIRE (peakIdx == 1000);
}

TEST_CASE ("AVDA never allocates while processing", "[avda][realtime]")
{
    const auto mode = GENERATE (AvdaMode::Natural, AvdaMode::Studio, AvdaMode::Intimate, AvdaMode::Broadcast,
                                AvdaMode::Singing, AvdaMode::PowerVocal, AvdaMode::Transparent);
    AvdaParameters p = modeDefaults (mode);
    p.autoGain = true;
    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (kFs, 512, 2);
    auto l = speechLike (3), r = speechLike (4);
    std::vector<float> telemetry (480 * kTelNumColumns);

    zygote::test::ScopedAllocationCounter counter;
    for (std::size_t offset = 0; offset + 480 <= l.size(); offset += 480)
    {
        float* ptrs[2] = { l.data() + offset, r.data() + offset };
        proc.setParameters (p); // parameter updates are part of the real-time contract too
        proc.process (ptrs, 2, 480, telemetry.data());
    }
    REQUIRE (counter.allocations() == 0);
}

TEST_CASE ("AVDA output does not depend on the block partition", "[avda][realtime]")
{
    const auto mode = GENERATE (AvdaMode::Studio, AvdaMode::Broadcast, AvdaMode::Singing);
    AvdaParameters p = modeDefaults (mode);
    p.autoGain = true;
    const auto l = speechLike (5), r = speechLike (6);
    const auto ref = renderAvda ({ l, r }, p, 512);
    const auto one = renderAvda ({ l, r }, p, 1);
    const auto rnd = renderAvda ({ l, r }, p, 0, 777);
    REQUIRE (ref.out == one.out);
    REQUIRE (ref.out == rnd.out);
    REQUIRE (ref.tel == rnd.tel);
}

TEST_CASE ("AVDA stays finite and bounded on pathological input", "[avda][robustness]")
{
    AvdaParameters p = modeDefaults (AvdaMode::PowerVocal);
    p.liftDb = 12.0;
    p.autoGain = true;
    const std::size_t n = (std::size_t) kFs;
    Signal sil (n, 0.0f), dc (n, 0.9f), square (n), withNan = noise (n, 9, -12.0);
    for (std::size_t i = 0; i < n; ++i)
        square[i] = ((i / 24) % 2) ? 1.0f : -1.0f;
    withNan[1000] = std::numeric_limits<float>::quiet_NaN();
    withNan[2000] = std::numeric_limits<float>::infinity();

    for (const auto* sig : { &sil, &dc, &square, &withNan })
    {
        const auto r = renderAvda ({ *sig }, p, 333);
        for (std::size_t i = 0; i < n; ++i)
        {
            REQUIRE (std::isfinite (r.out[0][i]));
            REQUIRE (tel (r, i, kTelGrBroadband) <= 30.0f + 1e-4f);
            REQUIRE (tel (r, i, kTelGrBroadband) >= -1e-4f);
        }
    }
    const auto r = renderAvda ({ sil }, p, 512);
    REQUIRE (*std::max_element (r.out[0].begin(), r.out[0].end()) == 0.0f); // silence in, silence out
}

TEST_CASE ("AVDA stereo: identical channels stay identical and match mono", "[avda]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Studio);
    const auto in = speechLike (10);
    const auto st = renderAvda ({ in, in }, p, 512);
    const auto mono = renderAvda ({ in }, p, 512);
    REQUIRE (st.out[0] == st.out[1]);
    REQUIRE (st.out[0] == mono.out[0]);
}

TEST_CASE ("AVDA leveler follows the static soft-knee curve (Transparent strategy)", "[avda][static]")
{
    const double fs = GENERATE (44100.0, 96000.0, 192000.0);
    AvdaParameters p = modeDefaults (AvdaMode::Transparent);
    p.thresholdDb = -30.0;
    p.ratio = 4.0;
    p.kneeDb = 6.0;
    p.peakCeilingDb = 40.0;
    for (double peakDb : { -40.0, -30.0, -20.0, -10.0 })
    {
        Signal sine ((std::size_t) std::lround (4.0 * fs));
        for (std::size_t i = 0; i < sine.size(); ++i)
            sine[i] = (float) (dbAmp (peakDb) * std::sin (2.0 * kPi * 1000.0 * (double) i / fs));
        const auto r = renderAvda ({ sine }, p, 512, 0, fs);
        const std::size_t last = sine.size() - 1;
        const double level = peakDb - 10.0 * std::log10 (2.0);
        INFO ("fs " << fs << " peak " << peakDb);
        REQUIRE_THAT (tel (r, last, kTelLevelerLevel), WithinAbs (level, 0.05));
        REQUIRE_THAT (tel (r, last, kTelGrBroadband), WithinAbs (softKneeGainReduction (level, -30.0, 4.0, 6.0), 0.05));
    }
}

//==================================================================================================
TEST_CASE ("Leveling engine: release memory makes release two-stage after sustained compression", "[avda][leveler]")
{
    auto runCase = [] (double loudSeconds) {
        LevelingEngine eng;
        eng.prepare (kFs);
        eng.setTimeConstants (0.008, 0.120, 1.2, 0.010);
        const LevelingEngine::Config cfg { -30.0, 1.0e9, 0.0, 1.0 };
        const double loud = dbToPower (-10.0), quiet = dbToPower (-60.0);
        double gr = 0.0;
        for (int i = 0; i < (int) (loudSeconds * kFs); ++i)
            gr = eng.process (loud, cfg, 0.0);
        const double initial = gr;
        for (int i = 0; i < (int) (0.300 * kFs); ++i)
            gr = eng.process (quiet, cfg, 0.0);
        return gr / initial;
    };
    const double afterLong = runCase (4.0);
    const double afterShort = runCase (0.05);
    REQUIRE (afterLong > 0.6);   // memory holds: slow second stage
    REQUIRE (afterShort < 0.15); // brief event: fast release dominates
}

TEST_CASE ("Leveling engine: freeze holds the gain reduction", "[avda][leveler]")
{
    LevelingEngine eng;
    eng.prepare (kFs);
    eng.setTimeConstants (0.008, 0.120, 1.2, 0.010);
    const LevelingEngine::Config cfg { -30.0, 4.0, 0.0, 0.0 };
    double gr = 0.0;
    for (int i = 0; i < (int) (1.0 * kFs); ++i)
        gr = eng.process (dbToPower (-10.0), cfg, 0.0);
    const double initial = gr;
    for (int i = 0; i < (int) (1.0 * kFs); ++i)
        gr = eng.process (dbToPower (-80.0), cfg, 1.0);
    REQUIRE_THAT (gr / initial, WithinAbs (std::exp (-1.0 / 5.0), 0.01)); // only the 5 s drift
}

TEST_CASE ("Phrase memory: activity follows a burst with a 200 ms hangover", "[avda][phrase]")
{
    PhraseMemory pm;
    pm.prepare (kFs);
    auto lvl = [] (double db) { return db; };
    PhraseMemory::Output o {};
    for (int i = 0; i < (int) (2.0 * kFs); ++i)
        o = pm.process (lvl (-75.0), dbToPower (-75.0), 0.0, false);
    REQUIRE_FALSE (o.active);
    REQUIRE_THAT (o.floorDb, WithinAbs (-75.0, 0.5));
    for (int i = 0; i < (int) (0.5 * kFs); ++i)
        o = pm.process (lvl (-20.0), dbToPower (-20.0), 0.0, false);
    REQUIRE (o.active);
    int samplesUntilInactive = 0;
    while (o.active && samplesUntilInactive < (int) kFs)
    {
        o = pm.process (lvl (-75.0), dbToPower (-75.0), 0.0, false);
        ++samplesUntilInactive;
    }
    REQUIRE_THAT (samplesUntilInactive / kFs, WithinAbs (0.200, 0.002));
}

//==================================================================================================
TEST_CASE ("Plosive detector fires on a pop, not on vowels, including low voices", "[avda][detectors]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Studio);
    auto s = concat ({ silence (kFs, 0.3), vowel (kFs, 1.2, 120.0, -14.0) });
    mixInto (s, pop (kFs, 0.08, 40.0, -6.0, 0.02), (std::size_t) (0.9 * kFs));
    const auto r = renderAvda ({ s }, p, 512);
    float popMax = 0.0f, vowelMax = 0.0f;
    for (std::size_t i = (std::size_t) (0.9 * kFs); i < (std::size_t) (0.96 * kFs); ++i)
        popMax = std::max (popMax, tel (r, i, kTelConfPlosive));
    for (std::size_t i = (std::size_t) (0.45 * kFs); i < (std::size_t) (0.85 * kFs); ++i)
        vowelMax = std::max (vowelMax, tel (r, i, kTelConfPlosive));
    REQUIRE (popMax > 0.8f);
    REQUIRE (vowelMax < 0.05f);

    // Low male voice with a strong fundamental (legitimate LF content): no sustained detection.
    const auto low = concat ({ silence (kFs, 0.3), vowel (kFs, 1.5, 85.0, -8.0) });
    const auto rl = renderAvda ({ low }, p, 512);
    float lowMax = 0.0f;
    for (std::size_t i = (std::size_t) (0.5 * kFs); i < low.size(); ++i)
        lowMax = std::max (lowMax, tel (rl, i, kTelConfPlosive));
    REQUIRE (lowMax < 0.05f);
}

TEST_CASE ("Sibilance detector fires on sibilant noise, not on vowels", "[avda][detectors]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Studio);
    auto s = concat ({ silence (kFs, 0.3), vowel (kFs, 0.8, 200.0, -12.0), silence (kFs, 0.05) });
    mixInto (s, bandNoise (kFs, 0.15, 6500.0, 1.0, -24.0, 3), (std::size_t) (1.15 * kFs));
    const auto r = renderAvda ({ s }, p, 512);
    float sibMax = 0.0f, vowelMax = 0.0f;
    for (std::size_t i = (std::size_t) (1.17 * kFs); i < (std::size_t) (1.28 * kFs); ++i)
        sibMax = std::max (sibMax, tel (r, i, kTelConfSibilance));
    for (std::size_t i = (std::size_t) (0.5 * kFs); i < (std::size_t) (1.05 * kFs); ++i)
        vowelMax = std::max (vowelMax, tel (r, i, kTelConfSibilance));
    REQUIRE (sibMax > 0.8f);
    REQUIRE (vowelMax < 0.05f);
}

TEST_CASE ("Articulation detector fires on consonant bursts, not on vibrato", "[avda][detectors]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Singing);
    auto s = concat ({ silence (kFs, 0.5), vowel (kFs, 2.0, 220.0, -10.0, 6.0, 0.02, 0.3) });
    const auto r = renderAvda ({ s }, p, 512);
    float vibMax = 0.0f;
    for (std::size_t i = (std::size_t) (0.8 * kFs); i < s.size(); ++i)
        vibMax = std::max (vibMax, tel (r, i, kTelConfArticulation));
    REQUIRE (vibMax < 0.05f);

    auto c = concat ({ silence (kFs, 0.5), vowel (kFs, 0.5, 180.0, -14.0), silence (kFs, 0.4) });
    mixInto (c, bandNoise (kFs, 0.03, 4000.0, 0.7, -24.0, 5), (std::size_t) (1.2 * kFs));
    const auto rc = renderAvda ({ c }, p, 512);
    float burstMax = 0.0f;
    for (std::size_t i = (std::size_t) (1.2 * kFs); i < (std::size_t) (1.24 * kFs); ++i)
        burstMax = std::max (burstMax, tel (rc, i, kTelConfArticulation));
    REQUIRE (burstMax > 0.7f);
}

TEST_CASE ("Mode changes are click-free", "[avda][smoothing]")
{
    const auto in = speechLike (12);
    AvdaProcessor proc;
    AvdaParameters p = modeDefaults (AvdaMode::Natural);
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    auto out = in;
    std::vector<float> telemetry (out.size() * kTelNumColumns);
    float maxStep = 0.0f;
    int modeIndex = 0;
    for (std::size_t offset = 0; offset + 512 <= out.size(); offset += 512)
    {
        if (offset % (512 * 20) == 0)
        {
            AvdaParameters q = modeDefaults ((AvdaMode) (modeIndex++ % kNumModes));
            q.thresholdDb = -30.0;
            proc.setParameters (q);
        }
        float* ptr[1] = { out.data() + offset };
        proc.process (ptr, 1, 512, telemetry.data() + offset * kTelNumColumns);
    }
    for (std::size_t i = 1; i + 1 < out.size() / 512 * 512; ++i)
        maxStep = std::max (maxStep, std::abs (telemetry[i * kTelNumColumns + kTelTotalGain]
                                               - telemetry[(i - 1) * kTelNumColumns + kTelTotalGain]));
    REQUIRE (maxStep < 1.0f); // dB per sample: no discontinuity in the applied gain
}

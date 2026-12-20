// Baseline compressors (docs/DSP_MATHEMATICS.md section 8): static curves, time constants,
// real-time safety and block-size invariance.
#include "DSP/Dynamics/BaselineCompressor.h"
#include "DSP/Dynamics/GainComputer.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <random>
#include <vector>

using namespace zygote::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
const char* typeName (BaselineType t)
{
    switch (t)
    {
        case BaselineType::PeakDecoupled: return "A";
        case BaselineType::PeakBranching: return "Ap";
        case BaselineType::Rms:           return "B";
        case BaselineType::CrestAdaptive: return "C";
        case BaselineType::DualRelease:   return "D";
        case BaselineType::DualFrontEnd:  return "E";
    }
    return "?";
}

/** Runs a constant (DC) input long enough to settle and returns the final GR. A DC input makes
    peak and power levels exact, so the result can be compared with the analytic curve. */
double settledGr (BaselineCompressor& comp, double amplitude, double fs, double seconds)
{
    std::vector<float> buf (4096);
    float* ch[1] = { buf.data() };
    int remaining = (int) (fs * seconds);
    while (remaining > 0)
    {
        const int n = std::min (remaining, (int) buf.size());
        std::fill (buf.begin(), buf.begin() + n, (float) amplitude);
        comp.process (ch, 1, n);
        remaining -= n;
    }
    return comp.getGainReductionDb();
}

std::vector<float> noise (int n, unsigned seed, float amp)
{
    std::mt19937 rng (seed);
    std::normal_distribution<float> d (0.0f, amp);
    std::vector<float> v ((std::size_t) n);
    for (auto& x : v)
        x = d (rng);
    return v;
}
} // namespace

TEST_CASE ("Baseline static curves match the analytic soft-knee curve", "[baseline]")
{
    const auto type = GENERATE (BaselineType::PeakDecoupled, BaselineType::PeakBranching, BaselineType::Rms,
                                BaselineType::CrestAdaptive, BaselineType::DualRelease, BaselineType::DualFrontEnd);
    const double knee = GENERATE (0.0, 6.0);
    INFO ("type " << typeName (type) << ", knee " << knee);

    const double fs = 48000.0;
    BaselineSettings s;
    s.type = type;
    s.thresholdDb = -24.0;
    s.ratio = 4.0;
    s.kneeDb = knee;

    for (double level : { -40.0, -27.0, -24.0, -21.0, -12.0, -3.0 })
    {
        BaselineCompressor comp;
        comp.setSettings (s);
        comp.prepare (fs, 1);
        const double gr = settledGr (comp, std::pow (10.0, level / 20.0), fs, 8.0);
        INFO ("level " << level);
        REQUIRE_THAT (gr, WithinAbs (softKneeGainReduction (level, s.thresholdDb, s.ratio, s.kneeDb), 0.01));
    }
}

TEST_CASE ("Branching baseline reproduces the attack and release time constants", "[baseline]")
{
    const double fs = GENERATE (44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0);
    BaselineSettings s;
    s.type = BaselineType::PeakBranching;
    s.thresholdDb = -30.0;
    s.ratio = 1.0e9; // limiter: GR demand = level - threshold
    s.attackMs = 5.0;
    s.releaseMs = 80.0;

    BaselineCompressor comp;
    comp.setSettings (s);
    comp.prepare (fs, 1);

    // Step from -40 dB (no GR) to -20 dB: demand jumps from 0 to 10 dB.
    float x = (float) std::pow (10.0, -20.0 / 20.0);
    float* ch[1] = { &x };
    const int attackSamples = (int) std::lround (5.0e-3 * fs);
    for (int i = 0; i < attackSamples; ++i)
    {
        x = (float) std::pow (10.0, -20.0 / 20.0);
        comp.process (ch, 1, 1);
    }
    REQUIRE_THAT (comp.getGainReductionDb(), WithinAbs (10.0 * (1.0 - std::exp (-1.0)), 0.05));

    settledGr (comp, std::pow (10.0, -20.0 / 20.0), fs, 0.2);
    const double start = comp.getGainReductionDb();
    const int releaseSamples = (int) std::lround (80.0e-3 * fs);
    for (int i = 0; i < releaseSamples; ++i)
    {
        x = (float) std::pow (10.0, -40.0 / 20.0);
        comp.process (ch, 1, 1);
    }
    REQUIRE_THAT (comp.getGainReductionDb(), WithinAbs (start * std::exp (-1.0), 0.05));
}

TEST_CASE ("Baselines never allocate while processing", "[baseline][realtime]")
{
    const auto type = GENERATE (BaselineType::PeakDecoupled, BaselineType::PeakBranching, BaselineType::Rms,
                                BaselineType::CrestAdaptive, BaselineType::DualRelease, BaselineType::DualFrontEnd);
    BaselineSettings s;
    s.type = type;
    BaselineCompressor comp;
    comp.setSettings (s);
    comp.prepare (48000.0, 2);

    auto l = noise (48000, 1, 0.3f), r = noise (48000, 2, 0.3f);
    float* ch[2] = { l.data(), r.data() };

    zygote::test::ScopedAllocationCounter counter;
    for (int offset = 0; offset + 480 <= 48000; offset += 480)
    {
        float* block[2] = { ch[0] + offset, ch[1] + offset };
        comp.process (block, 2, 480);
    }
    REQUIRE (counter.allocations() == 0);
}

TEST_CASE ("Baseline output does not depend on the block partition", "[baseline][realtime]")
{
    const auto type = GENERATE (BaselineType::PeakDecoupled, BaselineType::Rms, BaselineType::CrestAdaptive,
                                BaselineType::DualRelease, BaselineType::DualFrontEnd);
    BaselineSettings s;
    s.type = type;
    s.thresholdDb = -30.0;

    const auto input = noise (30000, 3, 0.2f);

    auto render = [&] (auto nextBlockSize) {
        BaselineCompressor comp;
        comp.setSettings (s);
        comp.prepare (48000.0, 1);
        auto buf = input;
        for (int offset = 0; offset < (int) buf.size();)
        {
            const int n = std::min ((int) buf.size() - offset, nextBlockSize());
            float* ch[1] = { buf.data() + offset };
            comp.process (ch, 1, n);
            offset += n;
        }
        return buf;
    };

    const auto ref = render ([] { return 512; });
    const auto single = render ([] { return 1; });
    std::mt19937 rng (99);
    std::uniform_int_distribution<int> d (1, 3000);
    const auto random = render ([&] { return d (rng); });

    REQUIRE (ref == single);
    REQUIRE (ref == random);
}

TEST_CASE ("Linked stereo applies identical gain to both channels", "[baseline]")
{
    BaselineSettings s;
    s.type = BaselineType::Rms;
    s.thresholdDb = -30.0;
    BaselineCompressor comp;
    comp.setSettings (s);
    comp.prepare (48000.0, 2);

    auto l = noise (20000, 4, 0.3f);
    auto r = noise (20000, 5, 0.05f);
    const auto l0 = l, r0 = r;
    float* ch[2] = { l.data(), r.data() };
    comp.process (ch, 2, 20000);

    for (std::size_t i = 0; i < l.size(); ++i)
        if (std::abs (l0[i]) > 1e-3f && std::abs (r0[i]) > 1e-3f)
            REQUIRE_THAT ((double) l[i] / l0[i], WithinAbs ((double) r[i] / r0[i], 1e-4));
}

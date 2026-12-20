// Delivery stage of the processor: loudness target, true-peak ceiling, output meter
// (docs/DSP_MATHEMATICS.md section 16). The components themselves are tested in LoudnessTests.cpp.
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Meters/LoudnessMeter.h"
#include "Support/TestSignals.h"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cmath>
#include <random>
#include <vector>

using namespace zygote::dsp;
using namespace zygote::test;

namespace
{
constexpr double kFs = 48000.0;

/** Speech-like material: phrases of harmonic syllables with random levels (+-3 dB) and pauses,
    peaks around peakDb, over a -70 dBFS noise floor. */
Signal phrases (double seconds, double peakDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> level (-3.0, 3.0), f0 (110.0, 190.0);
    Signal s;
    while ((double) s.size() < seconds * kFs)
    {
        for (int k = 0; k < 7; ++k)
        {
            auto v = vowel (kFs, 0.17, f0 (rng), peakDb + level (rng));
            const int fade = (int) (0.02 * kFs);
            for (int i = 0; i < fade; ++i)
            {
                const double g = 0.5 - 0.5 * std::cos (kPi * i / fade);
                v[(std::size_t) i] = (float) (v[(std::size_t) i] * g);
                v[v.size() - 1 - (std::size_t) i] = (float) (v[v.size() - 1 - (std::size_t) i] * g);
            }
            s.insert (s.end(), v.begin(), v.end());
            const auto gap = silence (kFs, 0.06);
            s.insert (s.end(), gap.begin(), gap.end());
        }
        const auto pause = silence (kFs, 0.5);
        s.insert (s.end(), pause.begin(), pause.end());
    }
    s.resize ((std::size_t) (seconds * kFs));
    std::normal_distribution<double> nd (0.0, dbAmp (-70.0));
    for (auto& v : s)
        v += (float) nd (rng);
    return s;
}

AvdaParameters base()
{
    auto p = modeDefaults (AvdaMode::Broadcast);
    p.syllable = p.distance = p.proximityRestore = 0.0;
    return p;
}

Signal render (const Signal& in, const AvdaParameters& p, AvdaProcessor* external = nullptr)
{
    AvdaProcessor local;
    AvdaProcessor& proc = external != nullptr ? *external : local;
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    Signal out = in;
    for (std::size_t offset = 0; offset < out.size(); offset += 512)
    {
        float* ptr = out.data() + offset;
        proc.process (&ptr, 1, (int) std::min<std::size_t> (512, out.size() - offset), nullptr);
    }
    return out;
}

struct Measured
{
    double integrated, truePeak;
};

Measured measure (const Signal& s, std::size_t from)
{
    LoudnessMeter m;
    m.prepare (kFs, 1);
    for (std::size_t i = from; i < s.size(); ++i)
    {
        const double v = s[i];
        m.push (&v, 1);
    }
    return { m.integratedLufs(), m.truePeakMaxDbtp() };
}
} // namespace

TEST_CASE ("The loudness target brings the output to the chosen integrated loudness", "[delivery]")
{
    const auto in = phrases (60.0, -26.0, 3);
    for (int index : { 1, 3, 4 }) // -23, -16, -14 LUFS
    {
        auto p = base();
        p.loudnessTarget = index;
        p.truePeak = true;
        p.truePeakCeilingDb = -1.0;
        const auto out = render (in, p);
        const auto m = measure (out, (std::size_t) (20.0 * kFs));
        INFO ("target " << kLoudnessTargetLufs[index] << " LUFS: integrated " << m.integrated << " LUFS, true peak " << m.truePeak << " dBTP");
        CHECK (std::abs (m.integrated - kLoudnessTargetLufs[index]) < 1.0);
        CHECK (m.truePeak <= -1.0 + 0.05);
    }
}

TEST_CASE ("The true-peak ceiling holds on hot material and adds its latency", "[delivery]")
{
    const auto in = phrases (8.0, -3.0, 5);
    auto p = base();
    p.outputGainDb = 12.0; // drive the output well over full scale
    p.truePeak = true;
    p.truePeakCeilingDb = -1.0;
    AvdaProcessor proc;
    const auto out = render (in, p, &proc);
    const auto m = measure (out, (std::size_t) (0.5 * kFs));
    INFO ("output true peak " << m.truePeak << " dBTP");
    CHECK (m.truePeak <= -1.0 + 0.05);
    CHECK (proc.getLatencySamples() > 0);

    // Bypassed with the ceiling on: the input delayed by the reported latency, bit-exact.
    p.bypass = true;
    AvdaProcessor bypassed;
    const auto through = render (in, p, &bypassed);
    const auto latency = (std::size_t) bypassed.getLatencySamples();
    bool exact = true;
    for (std::size_t i = 0; i + latency < through.size(); ++i)
        exact = exact && through[i + latency] == in[i];
    CHECK (exact);
}

TEST_CASE ("Switching the true-peak stage on and off does not click", "[delivery]")
{
    Signal tone = vowel (kFs, 3.0, 150.0, -12.0);
    AvdaProcessor proc;
    auto p = base();
    p.amount = 0.0;
    proc.setParameters (p);
    proc.prepare (kFs, 256, 1);
    Signal out = tone;
    for (std::size_t offset = 0; offset < out.size(); offset += 256)
    {
        const double t = (double) offset / kFs;
        p.truePeak = (t > 0.8 && t < 2.0);
        proc.setParameters (p);
        float* ptr = out.data() + offset;
        proc.process (&ptr, 1, (int) std::min<std::size_t> (256, out.size() - offset), nullptr);
    }
    double maxStepIn = 0.0, maxStepOut = 0.0;
    for (std::size_t i = 1; i < tone.size(); ++i)
        maxStepIn = std::max (maxStepIn, (double) std::abs (tone[i] - tone[i - 1]));
    for (std::size_t i = 1; i < out.size(); ++i)
        maxStepOut = std::max (maxStepOut, (double) std::abs (out[i] - out[i - 1]));
    INFO ("largest step: input " << maxStepIn << ", output " << maxStepOut);
    CHECK (maxStepOut < 1.3 * maxStepIn);
}

TEST_CASE ("The output meter follows the output and can be reset", "[delivery]")
{
    const auto in = phrases (12.0, -20.0, 9);
    AvdaProcessor proc;
    auto p = base();
    const auto out = render (in, p, &proc);
    const auto& t = proc.getBlockTelemetry();
    const auto reference = measure (out, 0);
    INFO ("meter " << t.integratedLufs << " LUFS, reference " << reference.integrated << " LUFS");
    CHECK (std::abs ((double) t.integratedLufs - reference.integrated) < 0.05);
    CHECK (std::isfinite (t.loudnessRangeLu));

    proc.resetLoudnessMeter();
    Signal one (512, 0.0f);
    float* ptr = one.data();
    proc.process (&ptr, 1, 512, nullptr);
    CHECK (std::isnan (proc.getBlockTelemetry().integratedLufs));
}

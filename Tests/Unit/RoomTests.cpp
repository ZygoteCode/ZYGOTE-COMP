// Room (late-reverberation) reduction inside the processor (docs/DSP_MATHEMATICS.md section 15).
#include "DSP/AVDA/AvdaProcessor.h"
#include "Support/Convolution.h"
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

struct Reverberant
{
    Signal signal;
    std::vector<std::size_t> starts, ends;
};

/** Harmonic bursts (180 ms, peaks -12 dBFS) separated by 400 ms gaps, convolved with an
    exponentially decaying noise impulse response (T60 0.6 s, direct-to-reverberant ratio 0 dB),
    plus a -70 dBFS noise floor. */
Reverberant reverberantBursts (double seconds)
{
    const auto n = (std::size_t) (seconds * kFs);
    std::vector<double> dry (n, 0.0);
    Reverberant r;
    double f0 = 140.0;
    for (std::size_t t = (std::size_t) (0.3 * kFs); t + (std::size_t) (0.6 * kFs) < n; t += (std::size_t) (0.58 * kFs))
    {
        auto v = vowel (kFs, 0.18, f0, -12.0);
        const int fadeN = (int) (0.02 * kFs);
        for (int i = 0; i < fadeN; ++i)
        {
            const double g = 0.5 - 0.5 * std::cos (kPi * i / fadeN);
            v[(std::size_t) i] = (float) (v[(std::size_t) i] * g);
            v[v.size() - 1 - (std::size_t) i] = (float) (v[v.size() - 1 - (std::size_t) i] * g);
        }
        for (std::size_t i = 0; i < v.size(); ++i)
            dry[t + i] = v[i];
        r.starts.push_back (t);
        r.ends.push_back (t + v.size());
        f0 = (f0 > 170.0) ? 130.0 : f0 + 9.0;
    }

    const double t60 = 0.6;
    const auto length = (std::size_t) (0.8 * kFs);
    std::vector<double> h (length, 0.0);
    std::mt19937 rng (5);
    std::normal_distribution<double> g (0.0, 1.0);
    double energy = 0.0;
    for (std::size_t i = (std::size_t) (0.005 * kFs); i < length; ++i)
    {
        h[i] = g (rng) * std::exp (-3.0 * std::log (10.0) * (double) i / (t60 * kFs));
        energy += h[i] * h[i];
    }
    const double scale = 1.0 / std::sqrt (energy); // reverberant energy = direct energy (DRR 0 dB)
    h[0] = 1.0 / scale;                             // direct sound (the whole response is scaled below)
    for (auto& v : h)
        v *= scale;
    const auto wet = convolve (dry, h);
    r.signal.assign (n, 0.0f);
    std::normal_distribution<double> noise (0.0, dbAmp (-70.0));
    for (std::size_t i = 0; i < n; ++i)
        r.signal[i] = (float) (wet[i] + noise (rng));
    return r;
}

AvdaParameters neutral (double lookaheadMs, double room)
{
    AvdaParameters p = modeDefaults (AvdaMode::Transparent);
    p.ratio = 1.0;
    p.kneeDb = 0.0;
    p.peakCeilingDb = 40.0;
    p.deEssDb = 0.0;
    p.plosiveCutDb = 0.0;
    p.sibilance = 0.0;
    p.plosive = 0.0;
    p.articulation = 0.0;
    p.phraseMemory = 0.0;
    p.liftDb = 0.0;
    p.amount = 1.0;
    p.lookaheadMs = lookaheadMs;
    p.room = room;
    return p;
}

Signal render (const Signal& in, const AvdaParameters& p, std::vector<float>* telemetry = nullptr)
{
    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    Signal out = in;
    if (telemetry != nullptr)
        telemetry->assign (in.size() * kTelNumColumns, 0.0f);
    for (std::size_t offset = 0; offset < out.size(); offset += 512)
    {
        float* ptr = out.data() + offset;
        const int len = (int) std::min<std::size_t> (512, out.size() - offset);
        proc.process (&ptr, 1, len, telemetry != nullptr ? telemetry->data() + offset * kTelNumColumns : nullptr);
    }
    return out;
}

/** Energy (dB) of `s` delayed by `latency` over [from, to) of the input timeline. */
double energyDb (const Signal& s, std::size_t latency, std::size_t from, std::size_t to)
{
    double acc = 0.0;
    std::size_t count = 0;
    for (std::size_t i = from; i < to && i + latency < s.size(); ++i)
    {
        acc += (double) s[i + latency] * s[i + latency];
        ++count;
    }
    return 10.0 * std::log10 (std::max (acc / (double) std::max<std::size_t> (count, 1), 1e-20));
}
} // namespace

TEST_CASE ("Room reduction lowers the reverberant tails and keeps the voice", "[room]")
{
    const auto r = reverberantBursts (16.0);
    const auto latency = (std::size_t) std::lround (0.020 * kFs);
    std::vector<float> tel;
    const auto plain = render (r.signal, neutral (20.0, 0.0));
    const auto reduced = render (r.signal, neutral (20.0, 1.0), &tel);

    double gapPlain = 0.0, gapReduced = 0.0, burstPlain = 0.0, burstReduced = 0.0;
    int count = 0;
    for (std::size_t b = 0; b + 1 < r.starts.size(); ++b)
    {
        if (r.starts[b] < (std::size_t) (6.0 * kFs)) // the T60 estimate needs a few decays
            continue;
        const std::size_t g0 = r.ends[b] + (std::size_t) (0.06 * kFs), g1 = r.starts[b + 1];
        const std::size_t b0 = r.starts[b] + (std::size_t) (0.03 * kFs), b1 = r.ends[b];
        gapPlain += energyDb (plain, latency, g0, g1);
        gapReduced += energyDb (reduced, latency, g0, g1);
        burstPlain += energyDb (plain, latency, b0, b1);
        burstReduced += energyDb (reduced, latency, b0, b1);
        ++count;
    }
    REQUIRE (count >= 10);
    const double gapDrop = (gapReduced - gapPlain) / count, burstDrop = (burstReduced - burstPlain) / count;
    const double t60 = tel[(r.signal.size() - 1) * kTelNumColumns + kTelRoomT60];
    INFO ("tails " << gapDrop << " dB, bursts " << burstDrop << " dB, estimated T60 " << t60 << " s");
    CHECK (gapDrop < -6.0);
    CHECK (burstDrop > -2.0);
    CHECK (t60 > 0.45);
    CHECK (t60 < 0.75);
}

TEST_CASE ("Room reduction needs a lookahead at least as long as its latency", "[room]")
{
    const auto r = reverberantBursts (4.0);
    // 10 ms is shorter than the 512-sample STFT frame at 48 kHz: the setting has no effect.
    CHECK (render (r.signal, neutral (10.0, 1.0)) == render (r.signal, neutral (10.0, 0.0)));
    // With the global Amount at 0 the processor stays bit-transparent (delayed by the lookahead).
    auto p = neutral (20.0, 1.0);
    p.amount = 0.0;
    const auto out = render (r.signal, p);
    const auto latency = (std::size_t) std::lround (0.020 * kFs);
    bool exact = true;
    for (std::size_t i = 0; i + latency < out.size(); ++i)
        exact = exact && out[i + latency] == r.signal[i];
    CHECK (exact);
}

TEST_CASE ("Room reduction fades in and out without steps", "[room]")
{
    // A steady harmonic tone: switching the stage on and off must not produce clicks. The largest
    // sample-to-sample change of the output may not exceed that of the input by more than 30 %.
    Signal tone = vowel (kFs, 3.0, 150.0, -12.0);
    AvdaProcessor proc;
    auto p = neutral (20.0, 0.0);
    proc.setParameters (p);
    proc.prepare (kFs, 256, 1);
    Signal out = tone;
    for (std::size_t offset = 0; offset < out.size(); offset += 256)
    {
        const double t = (double) offset / kFs;
        p.room = (t > 0.8 && t < 2.0) ? 1.0 : 0.0;
        proc.setParameters (p);
        float* ptr = out.data() + offset;
        proc.process (&ptr, 1, (int) std::min<std::size_t> (256, out.size() - offset), nullptr);
    }
    double maxStepIn = 0.0, maxStepOut = 0.0;
    for (std::size_t i = 1; i < tone.size(); ++i)
        maxStepIn = std::max (maxStepIn, (double) std::abs (tone[i] - tone[i - 1]));
    for (std::size_t i = (std::size_t) (0.1 * kFs); i < out.size(); ++i)
        maxStepOut = std::max (maxStepOut, (double) std::abs (out[i] - out[i - 1]));
    INFO ("largest step: input " << maxStepIn << ", output " << maxStepOut);
    CHECK (maxStepOut < 1.3 * maxStepIn);
}

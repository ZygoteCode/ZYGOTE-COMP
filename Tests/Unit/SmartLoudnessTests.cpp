// Smart loudness (v0.5): the loudness formula, the friction law (exact over a take), the belief about a phrase, the live stage,
// the noise guard, and the engine around them.
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Loudness/EarLoudness.h"
#include "DSP/Loudness/FrictionLaw.h"
#include "DSP/Loudness/LoudnessModel.h"
#include "DSP/Loudness/NoiseGuard.h"
#include "DSP/Loudness/PhraseBelief.h"
#include "DSP/Loudness/SmartLoudness.h"
#include "Support/AllocationCounter.h"
#include "Support/TestSignals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <random>

using namespace zygote::dsp;
using Catch::Matchers::WithinAbs;
namespace test = zygote::test;

namespace
{
double earOf (const std::vector<float>& s, double fs)
{
    EarLoudness e;
    e.prepare (fs);
    for (float x : s)
        e.push (x, 0.0);
    return e.evaluate();
}

/** Value of the functional for a trajectory (the integral of the law's slope, plus the movement). */
double costOf (const std::vector<double>& g, const std::vector<double>& w, const std::vector<double>& d, const std::vector<double>& p)
{
    const double a = std::log (10.0) / 10.0, corner = 10.0 * std::log10 (FrictionLaw::kCap);
    double s = 0.0;
    for (std::size_t t = 0; t < g.size(); ++t)
    {
        const double e = d[t] + g[t];
        s += w[t] * (e <= corner ? std::exp (a * e) / a - e : FrictionLaw::kCap / a - corner + (FrictionLaw::kCap - 1.0) * (e - corner));
        if (t > 0)
            s += p[t] * std::abs (g[t] - g[t - 1]);
    }
    return s;
}

struct Problem
{
    std::vector<double> w, d, p;
};

Problem randomProblem (unsigned seed, int n)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> gauss (0.0, 1.0);
    std::uniform_real_distribution<double> uniform (0.0, 1.0);
    Problem q;
    double phrase = 0.0;
    for (int t = 0; t < n; ++t)
    {
        if (t % 30 == 0)
            phrase = 6.0 * gauss (rng);
        q.d.push_back (std::clamp (phrase + 4.0 * gauss (rng), -20.0, 20.0));
        q.w.push_back (uniform (rng) < 0.6 ? 0.01 : 0.0);
        q.p.push_back (uniform (rng) < 0.2 ? 0.01 : 0.05 + 0.4 * uniform (rng));
    }
    return q;
}

std::vector<double> wholeTake (const Problem& q)
{
    std::vector<FrictionLaw::Bounds> b (q.w.size());
    FrictionLaw law;
    for (std::size_t t = 0; t < q.w.size(); ++t)
    {
        law.pass (q.p[t]);
        if (q.w[t] > 0.0)
            law.push (q.w[t], q.d[t]);
        b[t] = law.bounds (t + 1 < q.w.size() ? q.p[t + 1] : q.p[t]);
    }
    const auto end = law.bounds (1.0e-9);
    std::vector<double> g (q.w.size());
    FrictionLaw::solveBackwards (b, 0.5 * (end.lower + end.upper), g);
    return g;
}

AvdaParameters smartParameters (double loudness, int target = 3)
{
    auto p = modeDefaults (AvdaMode::Studio);
    p.loudness = loudness;
    p.loudnessTarget = target;
    return p;
}

/** Phrases of a vowel at the given levels (dB), 1.2 s each, 0.4 s apart, over a quiet room. */
test::Signal phrases (double fs, std::initializer_list<double> levels, double noiseDb = -75.0)
{
    test::Signal s = test::silence (fs, 0.3);
    for (double l : levels)
    {
        // Four syllables of 0.25 s with a 50 ms dip: something for a gain to hide in.
        for (int k = 0; k < 4; ++k)
        {
            auto v = test::vowel (fs, 0.25, 140.0, l);
            const int f = (int) (0.02 * fs), n = (int) v.size();
            for (int i = 0; i < f; ++i)
            {
                v[(std::size_t) i] *= (float) i / (float) f;
                v[(std::size_t) (n - 1 - i)] *= (float) i / (float) f;
            }
            s.insert (s.end(), v.begin(), v.end());
            const auto gap = test::silence (fs, 0.05);
            s.insert (s.end(), gap.begin(), gap.end());
        }
        const auto pause = test::silence (fs, 0.4);
        s.insert (s.end(), pause.begin(), pause.end());
    }
    std::mt19937 rng (3);
    std::normal_distribution<double> d (0.0, test::dbAmp (noiseDb));
    for (auto& x : s)
        x += (float) d (rng);
    return s;
}

std::vector<float> render (const AvdaParameters& p, const std::vector<float>& in, double fs, int block, std::vector<float>* telemetry = nullptr)
{
    AvdaProcessor avda;
    avda.setParameters (p);
    avda.prepare (fs, 4096, 1);
    auto out = in;
    if (telemetry != nullptr)
        telemetry->assign (in.size() * kTelNumColumns, 0.0f);
    std::mt19937 rng (11);
    for (std::size_t i = 0; i < out.size();)
    {
        const int n = (int) std::min<std::size_t> (block > 0 ? (std::size_t) block : 1 + rng() % 900, out.size() - i);
        float* ch[1] = { out.data() + i };
        avda.process (ch, 1, n, telemetry != nullptr ? telemetry->data() + i * kTelNumColumns : nullptr);
        i += (std::size_t) n;
    }
    return out;
}
} // namespace

TEST_CASE ("Ear loudness: a gain moves it by exactly that gain, one band reads like BS.1770", "[loudness][smart]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const auto v = test::vowel (fs, 0.2, 150.0, -20.0);
    auto louder = v;
    for (auto& x : louder)
        x *= 2.0f;
    CHECK_THAT (earOf (louder, fs) - earOf (v, fs), WithinAbs (20.0 * std::log10 (2.0), 1.0e-6));

    // A 1500 Hz sine fills one band only: the reading is the K-weighted level of BS.1770 (+-0.3 dB: the skirts of the window).
    std::vector<float> sine ((std::size_t) (0.2 * fs));
    for (std::size_t i = 0; i < sine.size(); ++i)
        sine[i] = (float) (0.1 * std::sin (2.0 * kPi * 1400.0 * (double) i / fs));
    LoudnessMeter m;
    m.prepare (fs, 1);
    std::vector<double> frame (1);
    for (int k = 0; k < (int) fs; ++k)
    {
        frame[0] = 0.1 * std::sin (2.0 * kPi * 1400.0 * k / fs);
        m.push (frame.data(), 1);
    }
    CHECK_THAT (earOf (sine, fs), WithinAbs ((double) m.momentaryLufs(), 0.4));

    CHECK (earOf (std::vector<float> (4800, 0.0f), fs) == EarLoudness::kSilenceDb);
}

TEST_CASE ("Ear loudness is power times spectral diversity", "[loudness][smart]")
{
    // The same power in one, two and eight bands: 20 log10 of the effective number of bands, (sum p^(1/3))^(3/2).
    std::array<double, EarLoudness::kBands> one {}, two {}, all {};
    one[2] = 1.0;
    two[2] = two[5] = 0.5;
    all.fill (1.0 / EarLoudness::kBands);
    const double base = EarLoudness::fromBands (one);
    CHECK_THAT (base, WithinAbs (-0.691, 1.0e-9));
    CHECK_THAT (EarLoudness::fromBands (two) - base, WithinAbs (20.0 * std::log10 (2.0), 1.0e-9));
    CHECK_THAT (EarLoudness::fromBands (all) - base, WithinAbs (20.0 * std::log10 (8.0), 1.0e-9));
}

TEST_CASE ("Friction law: the backward pass is the exact optimum for prices that change in time", "[loudness][smart]")
{
    for (unsigned seed = 1; seed <= 6; ++seed)
    {
        const auto q = randomProblem (seed, 240);
        const auto g = wholeTake (q);
        const double best = costOf (g, q.w, q.d, q.p);

        // Brute force: dynamic programming over every gain of a 0.25 dB grid.
        constexpr int k = 161; // -20 .. 20 dB
        auto gainOf = [] (int i) { return -20.0 + 0.25 * i; };
        std::vector<double> v (k, 0.0), next (k);
        for (std::size_t t = 0; t < q.w.size(); ++t)
        {
            for (int i = 0; i < k; ++i)
            {
                double m = v[(std::size_t) i];
                if (t > 0)
                    for (int j = 0; j < k; ++j)
                        m = std::min (m, v[(std::size_t) j] + q.p[t] * 0.25 * std::abs (i - j));
                next[(std::size_t) i] = m + costOf ({ gainOf (i) }, { q.w[t] }, { q.d[t] }, { q.p[t] });
            }
            v = next;
        }
        const double grid = *std::min_element (v.begin(), v.end());
        INFO ("seed " << seed << ": law " << best << ", brute force on the grid " << grid);
        CHECK (best <= grid + 1.0e-9);           // never worse than the grid
        CHECK (best >= grid - 0.02 * std::abs (grid)); // and no better than a grid can miss
    }
}

TEST_CASE ("Phrase belief: grows with the evidence, goes back to usual in a pause, learns how even a voice is", "[loudness][smart]")
{
    PhraseBelief b;
    auto run = [&b] (double seconds, double voice, double deviation) {
        for (int i = 0; i < (int) std::lround (seconds * 100.0); ++i)
            b.update (voice, deviation);
        return b.db();
    };
    // A phrase 6 dB louder than usual: hardly believed after 0.1 s, half after a second, mostly after three; never overdone.
    CHECK (run (0.1, 1.0, 6.0) < 1.5);
    const double one = run (0.9, 1.0, 6.0), three = run (2.0, 1.0, 6.0);
    CHECK (one > 2.0);
    CHECK (one < 5.5);
    CHECK (three > one);
    CHECK (three < 6.0);
    // Half a second of pause and it counts for little: the next phrase is a new one.
    CHECK (run (0.5, 0.0, -40.0) < 0.25 * three);

    // A voice that keeps its level is hardly followed, one that does not is.
    auto spreadAfter = [&] (double swing) {
        b.reset();
        for (int k = 0; k < 20; ++k)
        {
            run (1.5, 1.0, k % 2 == 0 ? swing : -swing);
            run (0.4, 0.0, -40.0);
        }
        return b.spreadDb();
    };
    const double even = spreadAfter (0.2), uneven = spreadAfter (6.0);
    CHECK (even < 0.75 * PhraseBelief::kFirstSpreadDb);
    CHECK (uneven > 3.5);
    spreadAfter (0.2);
    const double little = run (0.5, 1.0, 5.0);
    spreadAfter (6.0);
    CHECK (run (0.5, 1.0, 5.0) > 1.5 * little);
}

TEST_CASE ("Friction law: tolerance leaves small differences alone and moves no more than needed", "[loudness][smart]")
{
    std::vector<double> g { 0.0, 1.5, 1.5, 6.0, 6.0, -1.0, -1.0 };
    FrictionLaw::relax (g, 2.0);
    CHECK (g == std::vector<double> { 0.0, 0.0, 0.0, 4.0, 4.0, 1.0, 1.0 });
}

TEST_CASE ("Smart loudness, live: even phrases, on target, exact zero when off", "[loudness][smart][avda]")
{
    const double fs = 48000.0;
    const auto in = phrases (fs, { -18, -18, -27, -18, -30, -20, -28, -17, -26, -18, -29, -19 });
    std::vector<float> off, on;
    const auto a = render (smartParameters (0.0), in, fs, 512, &off);
    render (smartParameters (1.0), in, fs, 512, &on);

    auto column = [&] (const std::vector<float>& t, double seconds, TelemetryColumn c) { return t[(std::size_t) (seconds * fs) * kTelNumColumns + c]; };
    // 0 %: nothing of it runs.
    for (double s = 1.0; s < 18.0; s += 0.5)
    {
        CHECK (column (off, s, kTelPhraseGain) == 0.0f);
        CHECK (column (off, s, kTelNoiseGuard) == 0.0f);
    }
    // A soft phrase gets more gain than a loud one by its end (phrases 5 and 6 of 1.6 s each).
    const double soft = column (on, 0.3 + 4 * 1.6 + 1.15, kTelTargetGain), loud = column (on, 0.3 + 5 * 1.6 + 1.15, kTelTargetGain);
    CHECK (soft > loud + 1.5); // of 10 dB: after 1.2 s of a phrase no more is known
    REQUIRE (a.size() == in.size());

    // 50 % takes away about half as much.
    std::vector<float> half;
    render (smartParameters (0.5), in, fs, 512, &half);
    const double softHalf = column (half, 0.3 + 4 * 1.6 + 1.15, kTelTargetGain), loudHalf = column (half, 0.3 + 5 * 1.6 + 1.15, kTelTargetGain);
    CHECK_THAT ((softHalf - loudHalf) / (soft - loud), WithinAbs (0.5, 0.2));
}

TEST_CASE ("Smart loudness, live: an even voice is left alone", "[loudness][smart][avda]")
{
    const double fs = 48000.0;
    const auto in = phrases (fs, { -20, -20, -20, -20, -20, -20, -20, -20, -20, -20 });
    std::vector<float> on;
    render (smartParameters (1.0, 0), in, fs, 512, &on); // no target: the gain at rest is 0 dB
    double most = 0.0;
    for (std::size_t i = (std::size_t) (2.0 * fs); i < in.size(); i += 480)
        most = std::max (most, std::abs ((double) on[i * kTelNumColumns + kTelTargetGain]));
    CHECK (most < 0.6);
}

TEST_CASE ("Smart loudness does not depend on the block size and never allocates", "[loudness][smart][realtime]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0);
    const auto in = phrases (fs, { -18, -28, -20, -30, -18 });
    auto p = smartParameters (0.8, 4);
    p.truePeak = true;
    p.lookaheadMs = 20.0;
    p.distance = 1.0;
    const auto reference = render (p, in, fs, 512);
    for (int block : { 1, 37, 4096, 0 })
        CHECK (render (p, in, fs, block) == reference);

    AvdaProcessor avda;
    avda.setParameters (p);
    avda.prepare (fs, 512, 1);
    auto out = in;
    test::ScopedAllocationCounter counter;
    for (std::size_t i = 0; i + 512 <= out.size(); i += 512)
    {
        float* ch[1] = { out.data() + i };
        avda.process (ch, 1, 512);
    }
    CHECK (counter.allocations() == 0);
}

TEST_CASE ("Smart loudness hands its gain over when it is switched on and off", "[loudness][smart][avda]")
{
    const double fs = 48000.0;
    const auto in = phrases (fs, { -22, -22, -22, -22, -22, -22, -22, -22, -22, -22 });
    AvdaProcessor avda;
    auto p = smartParameters (0.0);
    avda.setParameters (p);
    avda.prepare (fs, 480, 1);
    std::vector<float> tel ((std::size_t) 480 * kTelNumColumns);
    double last = 0.0, step = 0.0;
    int blocks = 0;
    for (std::size_t i = 0; i + 480 <= in.size(); i += 480, ++blocks)
    {
        p.loudness = (blocks / 300) % 2 == 1 ? 1.0 : 0.0; // every 3 s
        avda.setParameters (p);
        std::vector<float> b (in.begin() + (std::ptrdiff_t) i, in.begin() + (std::ptrdiff_t) i + 480);
        float* ch[1] = { b.data() };
        avda.process (ch, 1, 480, tel.data());
        const double g = tel[kTelTargetGain];
        if (blocks % 300 == 0 && blocks > 300)
            step = std::max (step, std::abs (g - last));
        last = tel[(std::size_t) 479 * kTelNumColumns + kTelTargetGain];
    }
    CHECK (step < 0.05);
}

TEST_CASE ("Smart loudness starts from the gain it is told", "[loudness][smart][avda]")
{
    const double fs = 48000.0;
    const auto in = phrases (fs, { -26, -26, -26 });
    AvdaProcessor avda;
    avda.setParameters (smartParameters (1.0));
    avda.setKnownDeliveryGain (9.0, 3);
    avda.prepare (fs, 512, 1);
    auto out = in;
    std::vector<float> tel (in.size() * kTelNumColumns);
    float* ch[1] = { out.data() };
    avda.process (ch, 1, (int) in.size(), tel.data());
    CHECK_THAT ((double) tel[(std::size_t) (0.4 * fs) * kTelNumColumns + kTelTargetGain], WithinAbs (9.0, 1.0e-6));

    // Another target: what was known does not apply.
    avda.setParameters (smartParameters (1.0, 1));
    avda.reset();
    out = in;
    avda.process (ch, 1, (int) in.size(), tel.data());
    CHECK ((double) tel[(std::size_t) (0.4 * fs) * kTelNumColumns + kTelTargetGain] == 0.0);
}

TEST_CASE ("Noise guard: gives back in the pause what was added, leaves the voice and the start of words alone", "[loudness][smart]")
{
    const double fs = 48000.0;
    NoiseGuard guard;
    guard.prepare (fs);
    auto run = [&] (double seconds, double level, bool nucleus, double added) {
        double c = 0.0;
        for (int i = 0; i < (int) (seconds * fs); ++i)
            c = guard.process ({ level, true, -26.0, nucleus, added }, 1.0);
        return c;
    };
    // Room at -66 dB (the minimum reads -66, the background is taken as -62), voice at -26 (power -22), 14 dB of gain.
    run (0.5, -66.0, false, 14.0);
    CHECK (run (1.0, -24.0, true, 14.0) == 0.0);
    CHECK (run (0.09, -66.0, false, 14.0) == 0.0);           // between two words
    // Allowed: 50 dB under the delivered voice (-22 + 14 - 50 = -58). -62 + 14 = -48: 10 dB too loud.
    CHECK_THAT (run (1.0, -66.0, false, 14.0), WithinAbs (10.0, 0.05));
    CHECK (run (0.012, -24.0, true, 14.0) < 0.6);              // open again within 12 ms
    // It never takes away more than was added.
    run (1.0, -24.0, true, 3.0);
    CHECK (run (1.0, -66.0, false, 3.0) <= 3.0);
    // Background already inaudible: nothing to do.
    guard.reset();
    run (0.5, -90.0, false, 14.0);
    run (1.0, -24.0, true, 14.0);
    CHECK (run (1.0, -90.0, false, 14.0) == 0.0);
}

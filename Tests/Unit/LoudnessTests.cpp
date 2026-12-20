// Loudness meter (ITU-R BS.1770-4, EBU Tech 3341 / 3342) and true-peak limiter tests.
#include "DSP/Dynamics/TruePeakLimiter.h"
#include "DSP/Meters/LoudnessMeter.h"
#include "DSP/Meters/TruePeak.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <limits>
#include <random>
#include <vector>

using namespace zygote::dsp;

namespace
{
constexpr double kTwoPi = 2.0 * kPi;

double dbToLin (double db) { return std::pow (10.0, db / 20.0); }
double linToDb (double a) { return 20.0 * std::log10 (a); }

// ---------------------------------------------------------------------------------------------
//  Meter helpers
// ---------------------------------------------------------------------------------------------
struct Segment
{
    double seconds, dbfs;
};

/** Feeds a sine programme (peak level per segment, continuous phase) to the meter, same signal on
    every channel. */
void feedTone (LoudnessMeter& meter, double fs, double freq, std::initializer_list<Segment> segments, int channels)
{
    std::uint64_t n = 0;
    std::array<double, 2> frame {};
    for (const auto& seg : segments)
    {
        const auto count = (std::uint64_t) std::llround (seg.seconds * fs);
        const double a = dbToLin (seg.dbfs);
        for (std::uint64_t i = 0; i < count; ++i, ++n)
        {
            const double v = a * std::sin (kTwoPi * std::fmod (freq * (double) n / fs, 1.0));
            frame[0] = frame[1] = v;
            meter.push (frame.data(), channels);
        }
    }
}

LoudnessMeter makeMeter (double fs, int channels)
{
    LoudnessMeter m;
    m.prepare (fs, channels);
    return m;
}

std::complex<double> biquadResponse (const BiquadCoefficients& c, std::complex<double> z1)
{
    return (c.b0 + c.b1 * z1 + c.b2 * z1 * z1) / (1.0 + c.a1 * z1 + c.a2 * z1 * z1);
}

double kWeightingDb (double f, double fs)
{
    const auto k = kWeightingCoefficients (fs);
    const std::complex<double> z1 = std::polar (1.0, -kTwoPi * f / fs);
    return 20.0 * std::log10 (std::abs (biquadResponse (k.shelf, z1) * biquadResponse (k.highPass, z1)));
}

/** Exact BS.1770-4 integrated loudness and Tech 3342 loudness range of a mono programme, from all
    block energies kept in memory (reference for the histogram implementation). */
struct ExactLoudness
{
    double integrated, range;
};

ExactLoudness exactLoudness (const std::function<double (std::uint64_t)>& sample, std::uint64_t length, double fs)
{
    KWeightingFilter kw;
    kw.prepare (fs);
    const int sub = (int) std::lround (0.1 * fs);
    std::vector<double> subEnergies;
    double acc = 0.0;
    int count = 0;
    for (std::uint64_t n = 0; n < length; ++n)
    {
        const double z = kw.process (sample (n));
        acc += z * z;
        if (++count == sub)
        {
            subEnergies.push_back (acc / sub);
            acc = 0.0;
            count = 0;
        }
    }
    auto loudness = [] (double e) { return -0.691 + 10.0 * std::log10 (e); };
    auto meanOf = [&] (std::size_t end, std::size_t n) {
        double s = 0.0;
        for (std::size_t i = end + 1 - n; i <= end; ++i)
            s += subEnergies[i];
        return s / (double) n;
    };

    ExactLoudness r { std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::quiet_NaN() };
    std::vector<double> blocks, shorts;
    for (std::size_t j = 3; j < subEnergies.size(); ++j)
        blocks.push_back (meanOf (j, 4));
    for (std::size_t j = 29; j < subEnergies.size(); ++j)
        shorts.push_back (meanOf (j, 30));

    std::vector<double> gated;
    for (double e : blocks)
        if (e > 0.0 && loudness (e) > -70.0)
            gated.push_back (e);
    if (! gated.empty())
    {
        double sum = 0.0;
        for (double e : gated)
            sum += e;
        const double threshold = loudness (sum / (double) gated.size()) - 10.0;
        double s2 = 0.0;
        int n2 = 0;
        for (double e : gated)
            if (loudness (e) > threshold)
            {
                s2 += e;
                ++n2;
            }
        r.integrated = loudness (s2 / n2);
    }

    std::vector<double> stl;
    double sumS = 0.0;
    for (double e : shorts)
        if (e > 0.0 && loudness (e) > -70.0)
        {
            stl.push_back (loudness (e));
            sumS += e;
        }
    if (! stl.empty())
    {
        const double threshold = loudness (sumS / (double) stl.size()) - 20.0;
        std::vector<double> rel;
        for (double l : stl)
            if (l >= threshold)
                rel.push_back (l);
        std::sort (rel.begin(), rel.end());
        const auto n = rel.size();
        const auto lo = (std::size_t) std::llround ((double) (n - 1) * 0.10);
        const auto hi = (std::size_t) std::llround ((double) (n - 1) * 0.95);
        r.range = rel[hi] - rel[lo];
    }
    return r;
}

// ---------------------------------------------------------------------------------------------
//  Limiter helpers
// ---------------------------------------------------------------------------------------------
double referenceI0 (double x)
{
    double term = 1.0, sum = 1.0;
    for (int k = 1; k < 100; ++k)
    {
        term *= (x * x / 4.0) / ((double) k * k);
        sum += term;
    }
    return sum;
}

/** Independent high-precision true-peak reference: 32x polyphase Kaiser-windowed sinc, 128 taps per
    phase (beta 12, flat within 0.001 dB up to about 0.46 fs, > 100 dB image rejection), parabolic
    refinement at the local maxima of the 32x stream (residual grid error < 1e-5 dB), evaluated where
    every tap lies inside the signal. */
class ReferenceTruePeak
{
public:
    static constexpr int kFactor = 32, kHalf = 64;

    ReferenceTruePeak()
    {
        const double beta = 12.0, i0 = referenceI0 (beta);
        coeffs.assign ((std::size_t) kFactor, std::vector<double> ((std::size_t) (2 * kHalf), 0.0));
        for (int p = 1; p < kFactor; ++p)
        {
            auto& c = coeffs[(std::size_t) p];
            double sum = 0.0;
            for (int i = 0; i < 2 * kHalf; ++i)
            {
                const double d = (double) p / kFactor + (double) (kHalf - 1 - i);
                const double r = d / kHalf;
                c[(std::size_t) i] = std::sin (kPi * d) / (kPi * d) * referenceI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / i0;
                sum += c[(std::size_t) i];
            }
            for (auto& v : c)
                v /= sum;
        }
    }

    double maxAbs (const std::vector<double>& x) const
    {
        double peak = 0.0;
        const auto size = (std::ptrdiff_t) x.size();
        // q[0] = last point of the previous interval, q[1..32] = x(n + p / 32), q[33] = x[n + 1].
        std::array<double, kFactor + 2> q {};
        bool first = true;
        for (std::ptrdiff_t n = kHalf - 1; n + kHalf < size; ++n)
        {
            const double* base = x.data() + (n - kHalf + 1);
            q[1] = x[(std::size_t) n];
            for (int p = 1; p < kFactor; ++p)
            {
                const auto& c = coeffs[(std::size_t) p];
                double acc = 0.0;
                for (int i = 0; i < 2 * kHalf; ++i)
                    acc += c[(std::size_t) i] * base[i];
                q[(std::size_t) (p + 1)] = acc;
            }
            q[kFactor + 1] = x[(std::size_t) (n + 1)];
            for (int k = 1; k <= kFactor; ++k)
            {
                const double b = q[(std::size_t) k];
                peak = std::max (peak, std::abs (b));
                if (first && k == 1)
                    continue; // no left neighbour yet
                const double sign = b >= 0.0 ? 1.0 : -1.0;
                const double a = sign * q[(std::size_t) (k - 1)], bb = std::abs (b), c = sign * q[(std::size_t) (k + 1)];
                const double den = a - 2.0 * bb + c;
                if (bb >= a && bb >= c && den < 0.0)
                    peak = std::max (peak, bb - 0.125 * (a - c) * (a - c) / den);
            }
            first = false;
            q[0] = q[kFactor];
        }
        return peak;
    }

private:
    std::vector<std::vector<double>> coeffs;
};

const ReferenceTruePeak& reference()
{
    static const ReferenceTruePeak r;
    return r;
}

struct Stereo
{
    std::vector<double> l, r;
};

Stereo makeStereo (std::size_t n) { return { std::vector<double> (n, 0.0), std::vector<double> (n, 0.0) }; }

Stereo runLimiter (TruePeakLimiter& lim, const Stereo& in, double* maxGr = nullptr)
{
    Stereo out = makeStereo (in.l.size());
    double grMax = 0.0;
    for (std::size_t n = 0; n < in.l.size(); ++n)
    {
        std::array<double, 2> frame { in.l[n], in.r[n] };
        lim.process (frame.data(), 2);
        out.l[n] = frame[0];
        out.r[n] = frame[1];
        grMax = std::max (grMax, lim.gainReductionDb());
    }
    if (maxGr != nullptr)
        *maxGr = grMax;
    return out;
}

/** Stress signals of the true-peak limiter (ceiling c dBTP). */
Stereo stressSignal (int which, double fs, double c, std::size_t n)
{
    Stereo s = makeStereo (n);
    switch (which)
    {
        case 0: // fs/4 sine, 45 degree phase, true peak 6 dB over the ceiling (samples 3 dB over)
        {
            const double a = dbToLin (c + 6.0);
            for (std::size_t i = 0; i < n; ++i)
                s.l[i] = s.r[i] = a * std::sin (0.5 * kPi * (double) i + 0.25 * kPi);
            break;
        }
        case 1: // full-scale (naive) square wave, 1 kHz
            for (std::size_t i = 0; i < n; ++i)
                s.l[i] = s.r[i] = std::sin (kTwoPi * 1000.0 * (double) i / fs + 0.1) >= 0.0 ? 1.0 : -1.0;
            break;
        case 2: // independent white Gaussian noise per channel, peak 12 dB over the ceiling
        {
            std::mt19937 rng (1234u + (unsigned) fs);
            std::normal_distribution<double> d (0.0, 1.0);
            double peak = 0.0;
            for (std::size_t i = 0; i < n; ++i)
            {
                s.l[i] = d (rng);
                s.r[i] = d (rng);
                peak = std::max ({ peak, std::abs (s.l[i]), std::abs (s.r[i]) });
            }
            const double g = dbToLin (c + 12.0) / peak;
            for (std::size_t i = 0; i < n; ++i)
            {
                s.l[i] *= g;
                s.r[i] *= g;
            }
            break;
        }
        case 3: // 50 Hz sine bursts, 60 ms every 150 ms, abrupt on/off at the crest, 10 dB over
        {
            const double a = dbToLin (c + 10.0);
            const auto period = (std::size_t) std::lround (0.150 * fs), burst = (std::size_t) std::lround (0.060 * fs);
            for (std::size_t i = 0; i < n; ++i)
            {
                const std::size_t k = i % period;
                s.l[i] = s.r[i] = k < burst ? a * std::cos (kTwoPi * 50.0 * (double) k / fs) : 0.0;
            }
            break;
        }
        default: // single-sample impulse train, 12 dB over, every 100 samples, alternating sign
            for (std::size_t i = 50, k = 0; i < n; i += 100, ++k)
                s.l[i] = s.r[i] = (k % 2 == 0 ? 1.0 : -1.0) * dbToLin (c + 12.0);
            break;
    }
    return s;
}

const char* stressName (int which)
{
    static const char* names[] = { "fs/4 sine 45 deg +6 dB", "full-scale square", "white noise +12 dB", "50 Hz bursts +10 dB", "impulse train +12 dB" };
    return names[std::clamp (which, 0, 4)];
}

double samplePeak (const std::vector<double>& x)
{
    double p = 0.0;
    for (double v : x)
        p = std::max (p, std::abs (v));
    return p;
}
} // namespace

// =============================================================================================
//  K-weighting
// =============================================================================================
TEST_CASE ("K-weighting reproduces the BS.1770-4 coefficient table at 48 kHz", "[loudness]")
{
    const auto k = kWeightingCoefficients (48000.0);
    const std::array<double, 7> got { k.shelf.b0, k.shelf.b1, k.shelf.b2, k.shelf.a1, k.shelf.a2, k.highPass.a1, k.highPass.a2 };
    const std::array<double, 7> table { 1.53512485958697, -2.69169618940638, 1.19839281085285, -1.69065929318241,
                                        0.73248077421585, -1.99004745483398, 0.99007225036621 };
    double worst = 0.0;
    for (std::size_t i = 0; i < got.size(); ++i)
    {
        INFO ("coefficient " << i << ": " << got[i] << " vs " << table[i]);
        CHECK (std::abs (got[i] - table[i]) < 1.0e-6);
        worst = std::max (worst, std::abs (got[i] - table[i]));
    }
    CHECK (k.highPass.b0 == 1.0);
    CHECK (k.highPass.b1 == -2.0);
    CHECK (k.highPass.b2 == 1.0);
    std::printf ("[loudness] K-weighting vs BS.1770-4 table at 48 kHz: max |difference| %.3g\n", worst);
}

TEST_CASE ("K-weighting response at other rates matches 48 kHz within 0.05 dB up to 15 kHz", "[loudness]")
{
    for (double fs : { 44100.0, 96000.0, 192000.0 })
    {
        double worst = 0.0, worstF = 0.0;
        for (int i = 0; i <= 400; ++i)
        {
            const double f = 10.0 * std::pow (1500.0, i / 400.0); // 10 Hz .. 15 kHz, log spaced
            const double d = std::abs (kWeightingDb (f, fs) - kWeightingDb (f, 48000.0));
            if (d > worst)
            {
                worst = d;
                worstF = f;
            }
        }
        INFO ("fs " << fs << " worst " << worst << " dB at " << worstF << " Hz");
        CHECK (worst < 0.05);
        std::printf ("[loudness] K-weighting %6.0f Hz vs 48 kHz: max deviation %.4f dB at %.0f Hz\n", fs, worst, worstF);
    }
}

// =============================================================================================
//  EBU Tech 3341 / 3342 conformance (synthetic signals)
// =============================================================================================
TEST_CASE ("EBU Tech 3341 cases 1 and 2: stationary stereo sines", "[loudness]")
{
    const double fs = GENERATE (48000.0, 44100.0);
    for (double level : { -23.0, -33.0 })
    {
        auto m = makeMeter (fs, 2);
        feedTone (m, fs, 1000.0, { { 20.0, level } }, 2);
        INFO ("fs " << fs << " level " << level << ": M " << m.momentaryLufs() << " S " << m.shortTermLufs() << " I " << m.integratedLufs());
        CHECK (std::abs (m.momentaryLufs() - level) <= 0.1);
        CHECK (std::abs (m.shortTermLufs() - level) <= 0.1);
        CHECK (std::abs (m.integratedLufs() - level) <= 0.1);
    }
}

TEST_CASE ("EBU Tech 3341 cases 3 to 5: gated integrated loudness", "[loudness]")
{
    const double fs = GENERATE (48000.0, 44100.0);
    {
        auto m = makeMeter (fs, 2);
        feedTone (m, fs, 1000.0, { { 10.0, -36.0 }, { 60.0, -23.0 }, { 10.0, -36.0 } }, 2);
        INFO ("case 3, fs " << fs << ": I " << m.integratedLufs());
        CHECK (std::abs (m.integratedLufs() + 23.0) <= 0.1);
    }
    {
        auto m = makeMeter (fs, 2);
        feedTone (m, fs, 1000.0, { { 10.0, -72.0 }, { 10.0, -36.0 }, { 60.0, -23.0 }, { 10.0, -36.0 }, { 10.0, -72.0 } }, 2);
        INFO ("case 4, fs " << fs << ": I " << m.integratedLufs());
        CHECK (std::abs (m.integratedLufs() + 23.0) <= 0.1);
    }
    {
        auto m = makeMeter (fs, 2);
        feedTone (m, fs, 1000.0, { { 20.0, -26.0 }, { 20.1, -20.0 }, { 20.0, -26.0 } }, 2);
        INFO ("case 5, fs " << fs << ": I " << m.integratedLufs());
        CHECK (std::abs (m.integratedLufs() + 23.0) <= 0.1);
    }
}

TEST_CASE ("A mono programme is metered as one channel (3 LU below the same signal in stereo)", "[loudness]")
{
    const double fs = GENERATE (48000.0, 44100.0);
    auto m = makeMeter (fs, 1);
    feedTone (m, fs, 1000.0, { { 20.0, -23.0 } }, 1);
    INFO ("fs " << fs << ": M " << m.momentaryLufs() << " S " << m.shortTermLufs() << " I " << m.integratedLufs());
    CHECK (std::abs (m.momentaryLufs() + 26.0) <= 0.1);
    CHECK (std::abs (m.shortTermLufs() + 26.0) <= 0.1);
    CHECK (std::abs (m.integratedLufs() + 26.0) <= 0.1);
}

TEST_CASE ("EBU Tech 3342 loudness range cases 1 to 4", "[loudness]")
{
    const double fs = GENERATE (48000.0, 44100.0);
    struct Case
    {
        std::vector<Segment> segments;
        double expected;
    };
    const std::vector<Case> cases {
        { { { 20.0, -20.0 }, { 20.0, -30.0 } }, 10.0 },
        { { { 20.0, -20.0 }, { 20.0, -15.0 } }, 5.0 },
        { { { 20.0, -40.0 }, { 20.0, -20.0 } }, 20.0 },
        { { { 20.0, -50.0 }, { 20.0, -35.0 }, { 20.0, -20.0 }, { 20.0, -35.0 }, { 20.0, -50.0 } }, 15.0 },
    };
    int index = 1;
    for (const auto& c : cases)
    {
        auto m = makeMeter (fs, 2);
        std::uint64_t n = 0;
        std::array<double, 2> frame {};
        for (const auto& seg : c.segments)
        {
            const auto count = (std::uint64_t) std::llround (seg.seconds * fs);
            const double a = dbToLin (seg.dbfs);
            for (std::uint64_t i = 0; i < count; ++i, ++n)
            {
                frame[0] = frame[1] = a * std::sin (kTwoPi * std::fmod (1000.0 * (double) n / fs, 1.0));
                m.push (frame.data(), 2);
            }
        }
        INFO ("Tech 3342 case " << index << ", fs " << fs << ": LRA " << m.loudnessRangeLu() << " expected " << c.expected);
        CHECK (std::abs (m.loudnessRangeLu() - c.expected) <= 1.0);
        std::printf ("[loudness] Tech 3342 case %d at %.0f Hz: LRA %.2f LU (expected %.0f +- 1)\n", index, fs, m.loudnessRangeLu(), c.expected);
        ++index;
    }
}

TEST_CASE ("Histogram gating matches an exact all-blocks computation", "[loudness]")
{
    const double fs = GENERATE (48000.0, 44100.0);
    // 1 kHz mono tone whose level wanders continuously over ~60 dB, with a silent gap.
    const auto length = (std::uint64_t) std::llround (150.0 * fs);
    auto sample = [fs] (std::uint64_t n) {
        const double t = (double) n / fs;
        if (t > 60.0 && t < 68.0)
            return 0.0;
        const double level = -38.0 + 22.0 * std::sin (kTwoPi * t / 37.0) + 9.0 * std::sin (kTwoPi * t / 5.3 + 1.0);
        return dbToLin (level) * std::sin (kTwoPi * std::fmod (1000.0 * t, 1.0));
    };
    auto m = makeMeter (fs, 1);
    for (std::uint64_t n = 0; n < length; ++n)
    {
        const double v = sample (n);
        m.push (&v, 1);
    }
    const auto exact = exactLoudness (sample, length, fs);
    INFO ("fs " << fs << ": I " << m.integratedLufs() << " exact " << exact.integrated << ", LRA " << m.loudnessRangeLu() << " exact " << exact.range);
    CHECK (std::abs (m.integratedLufs() - exact.integrated) < 0.01);
    CHECK (std::abs (m.loudnessRangeLu() - exact.range) < 0.02);
    std::printf ("[loudness] histogram vs exact at %.0f Hz: I %.5f vs %.5f (diff %.2e LU), LRA %.4f vs %.4f (diff %.2e LU)\n", fs,
                 m.integratedLufs(), exact.integrated, m.integratedLufs() - exact.integrated, m.loudnessRangeLu(), exact.range,
                 m.loudnessRangeLu() - exact.range);
}

TEST_CASE ("Meter values are NaN until defined and update every 100 ms", "[loudness]")
{
    const double fs = 48000.0;
    auto m = makeMeter (fs, 2);
    CHECK (std::isnan (m.momentaryLufs()));
    CHECK (std::isnan (m.shortTermLufs()));
    CHECK (std::isnan (m.integratedLufs()));
    CHECK (std::isnan (m.loudnessRangeLu()));
    CHECK (std::isnan (m.truePeakMaxDbtp()));
    CHECK (std::isnan (m.samplePeakMaxDbfs()));
    CHECK (m.updateCount() == 0);
    CHECK (m.subBlockSamples() == 4800);

    std::array<double, 2> frame {};
    std::uint64_t n = 0;
    auto pushFor = [&] (double seconds, double amp) {
        const auto count = (std::uint64_t) std::llround (seconds * fs);
        for (std::uint64_t i = 0; i < count; ++i, ++n)
        {
            frame[0] = frame[1] = amp * std::sin (kTwoPi * std::fmod (1000.0 * (double) n / fs, 1.0));
            m.push (frame.data(), 2);
        }
    };
    pushFor (0.3, 0.1);
    CHECK (m.updateCount() == 3);
    CHECK (std::isnan (m.momentaryLufs()));
    CHECK (! std::isnan (m.truePeakMaxDbtp()));
    pushFor (0.1, 0.1);
    CHECK (m.updateCount() == 4);
    CHECK (! std::isnan (m.momentaryLufs()));
    CHECK (std::isnan (m.shortTermLufs()));
    CHECK (! std::isnan (m.integratedLufs()));
    CHECK (std::isnan (m.loudnessRangeLu()));
    pushFor (2.6, 0.1);
    CHECK (m.updateCount() == 30);
    CHECK (! std::isnan (m.shortTermLufs()));
    CHECK (! std::isnan (m.loudnessRangeLu()));

    // Silence only: integrated and range stay undefined, momentary reads the floor.
    auto s = makeMeter (fs, 2);
    frame = { 0.0, 0.0 };
    for (int i = 0; i < 48000 * 4; ++i)
        s.push (frame.data(), 2);
    CHECK (std::isnan (s.integratedLufs()));
    CHECK (std::isnan (s.loudnessRangeLu()));
    CHECK (s.momentaryLufs() == kFloorDb);
    CHECK (s.updateCount() == 40);

    // reset() returns to the undefined state.
    m.reset();
    CHECK (std::isnan (m.momentaryLufs()));
    CHECK (std::isnan (m.integratedLufs()));
    CHECK (m.updateCount() == 0);
}

// =============================================================================================
//  True peak (meter)
// =============================================================================================
TEST_CASE ("True-peak interpolator: Nyquist property and documented response", "[loudness]")
{
    constexpr int taps = TruePeakInterpolator::kTaps;
    for (int factor : { 4, 2 })
    {
        TruePeakInterpolator ip;
        ip.prepare (factor);
        REQUIRE (ip.factor() == factor);
        // Prototype at factor x fs: h[j L + p] = c_p[taps - 1 - j] (j = delay), phase 0 = impulse at j = 8.
        std::vector<double> h ((std::size_t) (taps * factor), 0.0);
        h[(std::size_t) (TruePeakInterpolator::kDelay * factor)] = 1.0;
        for (int p = 1; p < factor; ++p)
        {
            double sum = 0.0;
            for (int i = 0; i < taps; ++i)
            {
                h[(std::size_t) ((taps - 1 - i) * factor + p)] = ip.coefficient (p, i);
                sum += ip.coefficient (p, i);
            }
            CHECK (std::abs (sum - 1.0) < 1.0e-12);
        }
        auto responseDb = [&] (double f) { // f in cycles per input sample
            std::complex<double> acc = 0.0;
            for (std::size_t k = 0; k < h.size(); ++k)
                acc += h[k] * std::polar (1.0, -kTwoPi * f / factor * (double) k);
            return 20.0 * std::log10 (std::abs (acc) / factor + 1.0e-300);
        };
        double ripple = 0.0, image60 = -1.0e9, image65 = -1.0e9;
        for (int i = 0; i <= 380; ++i)
            ripple = std::max (ripple, std::abs (responseDb (0.001 * i)));
        const int steps = (int) std::lround ((0.5 * factor - 0.6) / 0.0005);
        for (int i = 0; i <= steps; ++i)
        {
            const double f = 0.6 + 0.0005 * i;
            image60 = std::max (image60, responseDb (f));
            if (f >= 0.65)
                image65 = std::max (image65, responseDb (f));
        }
        INFO ("factor " << factor << ": ripple " << ripple << " image >= 0.6 fs " << image60 << " >= 0.65 fs " << image65);
        CHECK (ripple < 0.01);
        CHECK (std::abs (responseDb (0.40) + 0.10) < 0.01);
        CHECK (std::abs (responseDb (0.42) + 0.38) < 0.01);
        CHECK (std::abs (responseDb (0.50) + 6.02) < 0.01);
        CHECK (image60 < -38.0);
        CHECK (image65 < -65.0);
        std::printf ("[loudness] interpolator %dx: passband ripple %.4f dB to 0.38 fs, %.3f dB at 0.40 fs, %.3f dB at fs/2, "
                     "images %.1f dB (>= 0.6 fs), %.1f dB (>= 0.65 fs)\n",
                     factor, ripple, responseDb (0.40), responseDb (0.50), image60, image65);
    }
    // Phase 0 reproduces the input samples exactly (Nyquist filter).
    TruePeakInterpolator ip;
    ip.prepare (4);
    std::array<double, taps> history {};
    for (int i = 0; i < taps; ++i)
        history[(std::size_t) i] = std::sin (1.7 * i) + 0.1 * i;
    std::array<double, 4> out {};
    ip.interpolate (history.data(), out.data());
    CHECK (out[0] == history[taps - 1 - TruePeakInterpolator::kDelay]);
    CHECK (TruePeakInterpolator::bs1770Factor (44100.0) == 4);
    CHECK (TruePeakInterpolator::bs1770Factor (88200.0) == 4);
    CHECK (TruePeakInterpolator::bs1770Factor (96000.0) == 2);
    CHECK (TruePeakInterpolator::bs1770Factor (176400.0) == 2);
    CHECK (TruePeakInterpolator::bs1770Factor (192000.0) == 1);
}

TEST_CASE ("True-peak meter: sines, fs/4 at 45 degrees and the grid error", "[loudness]")
{
    const double fs = GENERATE (48000.0, 44100.0);
    {
        auto m = makeMeter (fs, 2);
        feedTone (m, fs, 1000.0, { { 1.0, -6.0 } }, 2);
        INFO ("1 kHz at -6 dBFS, fs " << fs << ": " << m.truePeakMaxDbtp());
        CHECK (std::abs (m.truePeakMaxDbtp() + 6.0) <= 0.1);
        CHECK (m.samplePeakMaxDbfs() <= -6.0 + 1.0e-9);
    }
    // Tones fade in and out over 5 ms (raised cosine): an abrupt onset is a broadband step whose
    // reconstruction genuinely overshoots the sine amplitude.
    auto fade = [fs] (int i, int length) {
        const int ramp = (int) std::lround (0.005 * fs);
        const int edge = std::min (i, length - 1 - i);
        return edge >= ramp ? 1.0 : 0.5 - 0.5 * std::cos (kPi * edge / ramp);
    };
    {
        auto m = makeMeter (fs, 2);
        const double a = dbToLin (-6.0) * std::sqrt (2.0); // samples at +-a/sqrt(2) = -6.0 dBFS
        std::array<double, 2> frame {};
        const int length = (int) fs;
        for (int i = 0; i < length; ++i)
        {
            frame[0] = frame[1] = a * fade (i, length) * std::sin (0.5 * kPi * i + 0.25 * kPi);
            m.push (frame.data(), 2);
        }
        INFO ("fs/4 sine, fs " << fs << ": TP " << m.truePeakMaxDbtp() << " SP " << m.samplePeakMaxDbfs());
        CHECK (std::abs (m.samplePeakMaxDbfs() + 6.0) < 1.0e-6);
        CHECK (std::abs (m.truePeakMaxDbtp() + 2.99) <= 0.1);
        std::printf ("[loudness] fs/4 sine at 45 deg, %.0f Hz: sample peak %.3f dBFS, true peak %.4f dBTP\n", fs, m.samplePeakMaxDbfs(),
                     m.truePeakMaxDbtp());
    }
    std::mt19937 rng (77u);
    std::uniform_real_distribution<double> phase (0.0, kTwoPi);
    for (double f : { 5000.0, 10000.0, 15000.0 })
    {
        double lo = 1.0e9, hi = -1.0e9;
        for (int trial = 0; trial < 12; ++trial)
        {
            const double ph = phase (rng), level = -3.0;
            auto m = makeMeter (fs, 1);
            const double a = dbToLin (level);
            const int length = (int) (0.06 * fs);
            for (int i = 0; i < length; ++i)
            {
                const double v = a * fade (i, length) * std::sin (kTwoPi * f * i / fs + ph);
                m.push (&v, 1);
            }
            const double err = m.truePeakMaxDbtp() - level;
            lo = std::min (lo, err);
            hi = std::max (hi, err);
            INFO ("f " << f << " phase " << ph << " error " << err);
            CHECK (err <= 0.1);
            CHECK (err >= -0.5);
        }
        std::printf ("[loudness] true-peak reading of %5.0f Hz sines at %.0f Hz (12 random phases, 60 ms): error %+.4f .. %+.4f dB "
                     "(isolated-peak 4x grid bound %+.3f dB)\n",
                     f, fs, lo, hi, 20.0 * std::log10 (std::cos (kPi * f / (4.0 * fs))));
    }
}

TEST_CASE ("Loudness meter push() does not allocate", "[loudness]")
{
    auto m = makeMeter (48000.0, 2);
    std::array<double, 2> frame {};
    std::size_t allocations = 0;
    {
        zygote::test::ScopedAllocationCounter counter;
        for (int i = 0; i < 48000 * 5; ++i)
        {
            frame[0] = 0.3 * std::sin (kTwoPi * 997.0 * i / 48000.0);
            frame[1] = 0.2 * std::sin (kTwoPi * 211.0 * i / 48000.0);
            m.push (frame.data(), 2);
        }
        allocations = counter.allocations();
    }
    CHECK (allocations == 0);
    CHECK (m.updateCount() == 50);
}

// =============================================================================================
//  True-peak limiter
// =============================================================================================
TEST_CASE ("Reference true-peak interpolator is accurate (sanity check of the test oracle)", "[limiter]")
{
    for (double f : { 0.02, 0.25, 0.43 })
    {
        std::vector<double> x (4096);
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] = 0.5 * std::sin (kTwoPi * f * (double) i + 0.37);
        const double tp = reference().maxAbs (x);
        INFO ("f/fs " << f << ": " << tp);
        CHECK (std::abs (tp / 0.5 - 1.0) < 1.0e-4);
    }
}

TEST_CASE ("Limiter: exact latency and bit-exact passthrough below the ceiling", "[limiter]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    TruePeakLimiter lim;
    lim.prepare (fs, 2);
    const int latency = lim.latencySamples();
    CHECK (latency == TruePeakLimiter::kSidechainDelay + (int) std::lround (0.0015 * fs) + TruePeakLimiter::kSpan);
    std::printf ("[limiter] latency at %6.0f Hz: %d samples (%.3f ms)\n", fs, latency, 1000.0 * latency / fs);

    // Impulse below the ceiling: appears exactly `latency` samples later, unchanged.
    const auto n = (std::size_t) (latency + 400);
    Stereo in = makeStereo (n);
    in.l[10] = 0.25;
    in.r[10] = -0.125;
    double grMax = 0.0;
    const Stereo out = runLimiter (lim, in, &grMax);
    CHECK (grMax == 0.0);
    for (std::size_t i = 0; i < n; ++i)
    {
        const double el = i >= (std::size_t) latency ? in.l[i - (std::size_t) latency] : 0.0;
        const double er = i >= (std::size_t) latency ? in.r[i - (std::size_t) latency] : 0.0;
        if (out.l[i] != el || out.r[i] != er)
        {
            FAIL ("impulse mismatch at sample " << i);
        }
    }

    // Programme below the ceiling (1 kHz at -4 dBFS plus 3.3 kHz at -12 dBFS): bit-exact delayed copy.
    lim.reset();
    const auto m = (std::size_t) (0.5 * fs);
    Stereo tone = makeStereo (m);
    for (std::size_t i = 0; i < m; ++i)
    {
        tone.l[i] = dbToLin (-4.0) * std::sin (kTwoPi * 1000.0 * (double) i / fs) + dbToLin (-12.0) * std::sin (kTwoPi * 3300.0 * (double) i / fs);
        tone.r[i] = -0.7 * tone.l[i];
    }
    const Stereo toneOut = runLimiter (lim, tone, &grMax);
    CHECK (grMax == 0.0);
    bool exact = true;
    for (std::size_t i = (std::size_t) latency; i < m; ++i)
        exact = exact && toneOut.l[i] == tone.l[i - (std::size_t) latency] && toneOut.r[i] == tone.r[i - (std::size_t) latency];
    CHECK (exact);
}

TEST_CASE ("Limiter: output true peak stays at the ceiling on stress signals", "[limiter]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const double ceiling = -1.0;
    const auto n = (std::size_t) std::lround (0.4 * fs);
    double worstOver = -1.0e9;
    for (int which = 0; which < 5; ++which)
    {
        TruePeakLimiter lim;
        lim.prepare (fs, 2);
        lim.setCeilingDb (ceiling);
        const Stereo in = stressSignal (which, fs, ceiling, n);
        double grMax = 0.0;
        const Stereo out = runLimiter (lim, in, &grMax);
        const double tp = linToDb (std::max (reference().maxAbs (out.l), which == 2 ? reference().maxAbs (out.r) : 0.0));
        const double sp = std::max (samplePeak (out.l), samplePeak (out.r));
        INFO (stressName (which) << " at " << fs << " Hz: output TP " << tp << " dBTP, sample peak " << linToDb (sp) << " dBFS, max GR " << grMax);
        CHECK (tp <= ceiling + 0.1);
        CHECK (sp <= dbToLin (ceiling) * (1.0 + 1.0e-9));
        CHECK (grMax > 0.0);
        worstOver = std::max (worstOver, tp - ceiling);
        std::printf ("[limiter] %6.0f Hz %-24s output TP %+.3f dB re ceiling, sample peak %+.3f dB, max GR %.2f dB\n", fs, stressName (which),
                     tp - ceiling, linToDb (sp) - ceiling, grMax);
    }
    std::printf ("[limiter] %6.0f Hz worst output true peak re ceiling (32x reference): %+.3f dB\n", fs, worstOver);
}

TEST_CASE ("Limiter without the near-Nyquist guard: the 4x meter never reads above the ceiling", "[limiter]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const double ceiling = -1.0;
    const auto n = (std::size_t) std::lround (0.4 * fs);
    for (int which = 0; which < 5; ++which)
    {
        TruePeakLimiter lim;
        lim.prepare (fs, 2);
        lim.setNearNyquistGuard (false);
        const Stereo in = stressSignal (which, fs, ceiling, n);
        const Stereo out = runLimiter (lim, in);
        LoudnessMeter meter;
        meter.prepare (fs, 2);
        for (std::size_t i = 0; i < n; ++i)
        {
            const std::array<double, 2> frame { out.l[i], out.r[i] };
            meter.push (frame.data(), 2);
        }
        INFO (stressName (which) << " at " << fs << " Hz: meter TP " << meter.truePeakMaxDbtp());
        CHECK (meter.truePeakMaxDbtp() <= ceiling + 0.01);
        if (fs == 48000.0)
        {
            const double tp = linToDb (std::max (reference().maxAbs (out.l), reference().maxAbs (out.r)));
            std::printf ("[limiter] guard off, 48 kHz %-24s meter %+.3f dB, 32x reference %+.3f dB re ceiling\n", stressName (which),
                         meter.truePeakMaxDbtp() - ceiling, tp - ceiling);
        }
    }
}

TEST_CASE ("Limiter: near-Nyquist tones with and without the guard", "[limiter]")
{
    const double fs = 48000.0;
    const auto n = (std::size_t) (0.3 * fs);
    for (double f : { 0.36, 0.40, 0.42, 0.44 })
    {
        double grOn = 0.0, grOff = 0.0, tpOff = 0.0;
        for (bool guard : { true, false })
        {
            TruePeakLimiter lim;
            lim.prepare (fs, 2);
            lim.setNearNyquistGuard (guard);
            Stereo in = makeStereo (n);
            for (std::size_t i = 0; i < n; ++i)
                in.l[i] = in.r[i] = dbToLin (5.0) * std::sin (kTwoPi * f * (double) i + 0.3); // true peak +5 dBFS
            Stereo out = makeStereo (n);
            std::vector<double> gr (n);
            for (std::size_t i = 0; i < n; ++i)
            {
                std::array<double, 2> frame { in.l[i], in.r[i] };
                lim.process (frame.data(), 2);
                out.l[i] = frame[0];
                gr[i] = lim.gainReductionDb();
            }
            std::vector<double> tail (gr.begin() + (std::ptrdiff_t) (n / 2), gr.end());
            std::sort (tail.begin(), tail.end());
            const double median = tail[tail.size() / 2];
            if (guard)
                grOn = median;
            else
            {
                grOff = median;
                tpOff = linToDb (reference().maxAbs (std::vector<double> (out.l.begin() + (std::ptrdiff_t) (n / 2), out.l.end())));
            }
        }
        // Required reduction: 5 - (-1) = 6 dB.
        INFO ("f/fs " << f << ": GR guard on " << grOn << ", off " << grOff << ", TP off " << tpOff);
        CHECK (std::abs (grOff - 6.0) < 0.1);
        CHECK (tpOff <= -1.0 + 0.1);
        CHECK (grOn >= grOff - 1.0e-9);
        std::printf ("[limiter] %.2f fs tone at +5 dBFS: GR %.3f dB (guard off), %.3f dB (guard on), required 6 dB\n", f, grOff, grOn);
    }
}

TEST_CASE ("Limiter: reduction returns to exactly 0 after the release", "[limiter]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    TruePeakLimiter lim;
    lim.prepare (fs, 2);
    lim.setReleaseMs (80.0);
    const auto loud = (std::size_t) (0.3 * fs), quiet = (std::size_t) (1.5 * fs);
    Stereo in = makeStereo (loud + quiet);
    for (std::size_t i = 0; i < loud + quiet; ++i)
        in.l[i] = in.r[i] = (i < loud ? dbToLin (5.0) : dbToLin (-20.0)) * std::sin (kTwoPi * 1000.0 * (double) i / fs);
    Stereo out = makeStereo (loud + quiet);
    std::size_t zeroAt = 0;
    double grLoud = 0.0;
    for (std::size_t i = 0; i < loud + quiet; ++i)
    {
        std::array<double, 2> frame { in.l[i], in.r[i] };
        lim.process (frame.data(), 2);
        out.l[i] = frame[0];
        out.r[i] = frame[1];
        if (i < loud)
            grLoud = std::max (grLoud, lim.gainReductionDb());
        if (i >= loud && zeroAt == 0 && lim.gainReductionDb() == 0.0)
            zeroAt = i;
    }
    CHECK (grLoud > 5.5);
    CHECK (lim.gainReductionDb() == 0.0);
    REQUIRE (zeroAt > 0);
    const double seconds = (double) (zeroAt - loud) / fs;
    CHECK (seconds < 1.2);
    // Once released, the delayed input passes bit-exactly.
    const auto latency = (std::size_t) lim.latencySamples();
    bool exact = true;
    for (std::size_t i = zeroAt + 1; i < loud + quiet; ++i)
        exact = exact && out.l[i] == in.l[i - latency] && out.r[i] == in.r[i - latency];
    CHECK (exact);
    std::printf ("[limiter] %6.0f Hz: %.2f dB of reduction released to exactly 0 dB %.3f s after the loud part\n", fs, grLoud, seconds);
}

TEST_CASE ("Limiter: no allocation in process and identical runs", "[limiter]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const auto n = (std::size_t) std::lround (0.3 * fs);
    const Stereo in = stressSignal (2, fs, -1.0, n);

    TruePeakLimiter a, b;
    a.prepare (fs, 2);
    b.prepare (fs, 2);
    Stereo outA = makeStereo (n);
    std::size_t allocations = 0;
    {
        zygote::test::ScopedAllocationCounter counter;
        for (std::size_t i = 0; i < n; ++i)
        {
            std::array<double, 2> frame { in.l[i], in.r[i] };
            a.process (frame.data(), 2);
            outA.l[i] = frame[0];
            outA.r[i] = frame[1];
        }
        allocations = counter.allocations();
    }
    CHECK (allocations == 0);

    const Stereo outB = runLimiter (b, in);
    a.reset();
    const Stereo outC = runLimiter (a, in);
    CHECK (outA.l == outB.l);
    CHECK (outA.r == outB.r);
    CHECK (outA.l == outC.l);
    CHECK (outA.r == outC.r);
}

TEST_CASE ("Limiter: ceiling and release settings", "[limiter]")
{
    const double fs = 48000.0;
    const auto n = (std::size_t) std::lround (0.4 * fs);
    for (double ceiling : { -6.0, -0.1 })
    {
        TruePeakLimiter lim;
        lim.prepare (fs, 2);
        lim.setCeilingDb (ceiling);
        const Stereo out = runLimiter (lim, stressSignal (0, fs, ceiling, n));
        const double tp = linToDb (reference().maxAbs (out.l));
        INFO ("ceiling " << ceiling << ": TP " << tp);
        CHECK (tp <= ceiling + 0.1);
        CHECK (tp >= ceiling - 0.1);
    }
    TruePeakLimiter lim;
    lim.setCeilingDb (-40.0);
    CHECK (lim.getCeilingDb() == -20.0);
    lim.setCeilingDb (3.0);
    CHECK (lim.getCeilingDb() == 0.0);
    CHECK (lim.getReleaseMs() == TruePeakLimiter::kDefaultReleaseMs);
    CHECK (lim.getNearNyquistGuard());
}

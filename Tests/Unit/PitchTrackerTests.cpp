// YIN pitch / periodicity tracker (DSP_MATHEMATICS section 12.2).
#include "DSP/Spectral/PitchTracker.h"
#include "Support/TestSignals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <random>
#include <vector>

using namespace zygote::dsp;
using namespace zygote::test;

namespace
{
struct Track
{
    std::vector<double> f0, periodicity;
};

Track run (const Signal& x, double fs, int blockSize = 0)
{
    PitchTracker tracker;
    tracker.prepare (fs);
    Track t;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        tracker.push (x[i], (std::uint64_t) i);
        if (i % 480 == 0)
        {
            t.f0.push_back (tracker.f0());
            t.periodicity.push_back (tracker.periodicity());
        }
    }
    (void) blockSize;
    return t;
}

/** Harmonic tone with 1/k harmonics up to 4 kHz (vowel-like source). */
Signal harmonic (double fs, double seconds, double f0, double peakDb) { return vowel (fs, seconds, f0, peakDb); }
} // namespace

TEST_CASE ("Pitch tracker finds the fundamental of harmonic tones within 1 %", "[pitch]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0);
    for (double f0 : { 70.0, 115.0, 220.0, 440.0, 800.0 })
    {
        const auto t = run (harmonic (fs, 1.0, f0, -12.0), fs);
        // Skip the first 0.2 s (buffer filling), then every estimate must be accurate.
        for (std::size_t k = (std::size_t) (0.2 * fs / 480); k < t.f0.size(); ++k)
        {
            INFO ("fs " << fs << " f0 " << f0 << " estimate " << t.f0[k]);
            REQUIRE (std::abs (t.f0[k] / f0 - 1.0) < 0.01);
            REQUIRE (t.periodicity[k] > 0.85);
        }
    }
}

TEST_CASE ("Pitch tracker reports low periodicity on noise and silence", "[pitch]")
{
    const double fs = 48000.0;
    std::mt19937 rng (5);
    std::normal_distribution<double> d (0.0, 0.05);
    Signal noise ((std::size_t) fs);
    for (auto& v : noise)
        v = (float) d (rng);
    const auto t = run (noise, fs);
    double mean = 0.0;
    int n = 0;
    for (std::size_t k = 20; k < t.periodicity.size(); ++k, ++n)
        mean += t.periodicity[k];
    CHECK (mean / n < 0.5);

    const auto s = run (silence (fs, 1.0), fs);
    CHECK (s.periodicity.back() == 0.0);
}

TEST_CASE ("Pitch tracker follows a pitch change", "[pitch]")
{
    const double fs = 48000.0;
    const auto x = concat ({ harmonic (fs, 0.6, 120.0, -12.0), harmonic (fs, 0.6, 180.0, -12.0) });
    const auto t = run (x, fs);
    CHECK (std::abs (t.f0[(std::size_t) (0.5 * fs / 480)] - 120.0) < 1.5);
    CHECK (std::abs (t.f0.back() - 180.0) < 1.8);
}

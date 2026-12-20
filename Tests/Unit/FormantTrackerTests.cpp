// Formant tracker for the vowel normalisation of the distance cues (docs/DSP_MATHEMATICS.md 12.8).
#include "DSP/Spectral/FormantTracker.h"
#include "DSP/Spectral/Svf.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdint>
#include <tuple>
#include <vector>

using namespace zygote::dsp;

namespace
{
struct VowelSpec
{
    const char* name;
    double f1, f2, f3;
};

/** Glottal-like source (harmonics 1/k, f0) through three formant resonators (SVF band-passes). */
std::vector<double> vowelSignal (double fs, double seconds, double f0, const VowelSpec& v)
{
    const auto n = (std::size_t) (seconds * fs);
    std::vector<double> x (n, 0.0);
    for (std::size_t i = 0; i < n; ++i)
    {
        double s = 0.0;
        for (int k = 1; k * f0 < 0.45 * fs; ++k)
            s += std::sin (2.0 * kPi * f0 * k * (double) i / fs) / k;
        x[i] = s;
    }
    std::vector<double> y (n, 0.0);
    for (const auto [f, q, g] : { std::tuple { v.f1, 6.0, 1.0 }, std::tuple { v.f2, 10.0, 0.5 }, std::tuple { v.f3, 12.0, 0.25 } })
    {
        Svf r;
        r.setParameters (f, q, fs);
        for (std::size_t i = 0; i < n; ++i)
            y[i] += g * r.process (x[i]).bp;
    }
    return y;
}
} // namespace

TEST_CASE ("The formant tracker finds F1 and F2 and labels the five vowels apart", "[formant]")
{
    const VowelSpec vowels[] = { { "a", 730.0, 1090.0, 2440.0 }, { "e", 530.0, 1840.0, 2480.0 }, { "i", 270.0, 2290.0, 3010.0 },
                                 { "o", 570.0, 840.0, 2410.0 }, { "u", 300.0, 870.0, 2240.0 } };
    for (double fs : { 44100.0, 48000.0, 96000.0 })
        for (double f0 : { 110.0, 180.0 })
        {
            std::vector<int> cells;
            for (const auto& v : vowels)
            {
                FormantTracker t;
                t.prepare (fs);
                const auto x = vowelSignal (fs, 0.4, f0, v);
                for (std::size_t i = 0; i < x.size(); ++i)
                    t.push (x[i], (std::uint64_t) i);
                INFO ("fs " << fs << ", f0 " << f0 << ", vowel " << v.name << ": F1 " << t.f1() << " Hz, F2 " << t.f2() << " Hz, cell "
                            << t.vowelCell());
                // Linear prediction is pulled towards the harmonics when F0 is high.
                CHECK (std::abs (t.f1() / v.f1 - 1.0) < 0.25);
                CHECK (std::abs (t.f2() / v.f2 - 1.0) < 0.20);
                if (f0 < 120.0)
                    CHECK (t.vowelCell() == FormantTracker::cellOf (v.f1, v.f2));
                cells.push_back (t.vowelCell());
            }
            for (std::size_t a = 0; a < cells.size(); ++a)
                for (std::size_t b = a + 1; b < cells.size(); ++b)
                    CHECK (cells[a] != cells[b]);
        }
}

TEST_CASE ("The formant tracker reports no vowel in silence", "[formant]")
{
    FormantTracker t;
    t.prepare (48000.0);
    for (std::uint64_t i = 0; i < 48000; ++i)
        t.push (0.0, i);
    CHECK (t.vowelCell() == -1);
}

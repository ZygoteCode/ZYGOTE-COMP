// Circuit-inspired colouration (docs/DSP_MATHEMATICS.md section 7): identity when off, measured
// harmonic behaviour, no DC from the even-order model, low-frequency-only transformer model.
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/CircuitModels/CharacterStage.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <vector>

using namespace zygote::dsp;

namespace
{
/** Amplitude of harmonic h of f in y (single-bin DFT over an integer number of periods). */
double harmonic (const std::vector<double>& y, double f, int h, double fs)
{
    const int n = (int) y.size();
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; ++i)
    {
        const double ph = 2.0 * kPi * f * h * i / fs;
        re += y[(size_t) i] * std::cos (ph);
        im += y[(size_t) i] * std::sin (ph);
    }
    return 2.0 * std::sqrt (re * re + im * im) / n;
}

std::vector<double> run (CharacterChannel& c, double f, double amp, double fetDrive, double trDrive, double gr, double fs)
{
    std::vector<double> out;
    const int warm = (int) fs, n = (int) fs; // 1 s warm-up, 1 s measured (integer periods for 50/1000 Hz)
    for (int i = 0; i < warm + n; ++i)
    {
        const double y = c.process (amp * std::sin (2.0 * kPi * f * i / fs), fetDrive, trDrive, gr);
        if (i >= warm)
            out.push_back (y);
    }
    return out;
}
} // namespace

TEST_CASE ("Character stage is the exact identity at zero drive", "[character]")
{
    CharacterChannel c;
    c.prepare (48000.0);
    for (int i = 0; i < 48000; ++i)
    {
        const double x = 0.7 * std::sin (0.01 * i) + 0.1 * std::sin (0.37 * i);
        REQUIRE (c.process (x, 0.0, 0.0, 12.0) == x);
    }
}

TEST_CASE ("FET-inspired model: second harmonic grows with drive and with gain reduction, no DC", "[character]")
{
    const double fs = 48000.0;
    double previous = 0.0;
    for (double drive : { 0.2, 0.5, 1.0 })
    {
        CharacterChannel c;
        c.prepare (fs);
        const auto y = run (c, 1000.0, 0.5, drive, 0.0, 6.0, fs);
        const double h2 = harmonic (y, 1000.0, 2, fs);
        REQUIRE (h2 > previous);
        previous = h2;
        double mean = 0.0;
        for (double v : y)
            mean += v;
        REQUIRE (std::abs (mean / (double) y.size()) < 1.0e-3);
    }
    CharacterChannel low, high;
    low.prepare (fs);
    high.prepare (fs);
    REQUIRE (harmonic (run (high, 1000.0, 0.5, 0.5, 0.0, 12.0, fs), 1000.0, 2, fs)
             > 2.0 * harmonic (run (low, 1000.0, 0.5, 0.5, 0.0, 0.0, fs), 1000.0, 2, fs));
}

TEST_CASE ("Transformer-inspired model saturates low frequencies, leaves mids nearly untouched", "[character]")
{
    const double fs = 48000.0;
    CharacterChannel a, b;
    a.prepare (fs);
    b.prepare (fs);
    const auto lowTone = run (a, 50.0, 0.8, 0.0, 0.8, 0.0, fs);
    const auto midTone = run (b, 1000.0, 0.8, 0.0, 0.8, 0.0, fs);
    const double h3Low = harmonic (lowTone, 50.0, 3, fs) / harmonic (lowTone, 50.0, 1, fs);
    const double h3Mid = harmonic (midTone, 1000.0, 3, fs) / harmonic (midTone, 1000.0, 1, fs);
    REQUIRE (h3Low > 0.01);         // audible third harmonic at 50 Hz
    REQUIRE (h3Mid < h3Low / 20.0); // at 1 kHz the low band carries almost nothing
}

TEST_CASE ("AVDA with Character Off stays bit-transparent at Amount 0; switching model is click-free", "[character][avda]")
{
    AvdaParameters p = modeDefaults (AvdaMode::Studio);
    p.amount = 0.0;
    p.character = CharacterType::Off;
    p.drive = 1.0;
    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (48000.0, 512, 1);
    std::vector<float> x (48000);
    for (size_t i = 0; i < x.size(); ++i)
        x[i] = (float) (0.4 * std::sin (2.0 * kPi * 220.0 * (double) i / 48000.0));
    auto y = x;
    float* ch[1] = { y.data() };
    proc.process (ch, 1, (int) y.size());
    REQUIRE (y == x);

    // Switch to the FET model mid-stream: the output changes smoothly (no step larger than the signal's own).
    p.character = CharacterType::FetInspired;
    proc.setParameters (p);
    auto z = x;
    float* cz[1] = { z.data() };
    proc.process (cz, 1, (int) z.size());
    double maxJump = 0.0;
    for (size_t i = 1; i < z.size(); ++i)
        maxJump = std::max (maxJump, std::abs ((double) (z[i] - x[i]) - (double) (z[i - 1] - x[i - 1])));
    REQUIRE (maxJump < 0.01);
}

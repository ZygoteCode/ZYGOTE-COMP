// Unit tests for the canonical DSP primitives (docs/DSP_MATHEMATICS.md, sections 1-2).
#include "DSP/Core/MathUtils.h"
#include "DSP/Core/OnePole.h"
#include "DSP/Dynamics/GainComputer.h"
#include "DSP/Spectral/Svf.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <random>
#include <vector>

using namespace zygote::dsp;
using Catch::Matchers::WithinAbs;
using Catch::Matchers::WithinRel;

namespace
{
/** Steady-state peak amplitude of filter output for a unit sine at frequency f. */
template <typename Fn>
double steadyStateGain (Fn&& filter, double f, double fs)
{
    const int warmup = (int) (fs * 0.5);
    const int measure = (int) (fs * 0.25);
    double peak = 0.0;
    for (int n = 0; n < warmup + measure; ++n)
    {
        const double y = filter (std::sin (2.0 * kPi * f * n / fs));
        if (n >= warmup)
            peak = std::max (peak, std::abs (y));
    }
    return peak;
}
} // namespace

TEST_CASE ("dB conversions are inverse and floored", "[primitives]")
{
    REQUIRE_THAT (amplitudeToDb (dbToAmplitude (-17.25)), WithinAbs (-17.25, 1e-9));
    REQUIRE_THAT (powerToDb (dbToPower (-42.5)), WithinAbs (-42.5, 1e-9));
    REQUIRE_THAT (amplitudeToDb (0.0), WithinAbs (kFloorDb, 1e-9));
    REQUIRE_THAT (powerToDb (0.0), WithinAbs (kFloorDb, 1e-9));
}

TEST_CASE ("smoothstep is bounded, monotone and hits its end points", "[primitives]")
{
    REQUIRE (smoothstep (-1.0, 0.0, 1.0) == 0.0);
    REQUIRE (smoothstep (2.0, 0.0, 1.0) == 1.0);
    REQUIRE_THAT (smoothstep (0.5, 0.0, 1.0), WithinAbs (0.5, 1e-12));
    double prev = 0.0;
    for (double x = -2.0; x <= 3.0; x += 0.01)
    {
        const double s = smoothstep (x, 0.0, 1.0);
        REQUIRE (s >= prev);
        REQUIRE (s >= 0.0);
        REQUIRE (s <= 1.0);
        prev = s;
    }
}

TEST_CASE ("one-pole step response reaches 63.2 % after one time constant", "[primitives]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0, 192000.0);
    const double tau = GENERATE (0.001, 0.010, 0.250);
    OnePole lp;
    lp.setTimeConstant (tau, fs);
    const int n63 = (int) std::lround (tau * fs);
    double y = 0.0;
    for (int n = 0; n < n63; ++n)
        y = lp.process (1.0);
    REQUIRE_THAT (y, WithinAbs (1.0 - std::exp (-1.0), 2.0 / (tau * fs) + 1e-9));
}

TEST_CASE ("attack/release smoother uses the attack coefficient upwards only", "[primitives]")
{
    AttackRelease ar;
    ar.setTimes (0.001, 0.100, 48000.0);
    for (int n = 0; n < 480; ++n) // 10 ms = 10 attack time constants
        ar.process (10.0);
    REQUIRE (ar.value() > 9.99);
    for (int n = 0; n < 4800; ++n) // 100 ms = 1 release time constant
        ar.process (0.0);
    REQUIRE_THAT (ar.value(), WithinRel (10.0 * std::exp (-1.0), 0.01));
}

TEST_CASE ("SVF outputs are exactly complementary", "[primitives][svf]")
{
    Svf svf;
    svf.setParameters (1234.0, 0.8, 48000.0);
    std::mt19937 rng (7);
    std::uniform_real_distribution<double> dist (-1.0, 1.0);
    for (int n = 0; n < 20000; ++n)
    {
        const double x = dist (rng);
        const auto o = svf.process (x);
        REQUIRE_THAT (o.lp + o.bpNormalised + o.hp, WithinAbs (x, 1e-12));
    }
}

TEST_CASE ("SVF magnitude responses match the analog prototype", "[primitives][svf]")
{
    const double fs = GENERATE (44100.0, 96000.0);
    const double fc = 1000.0;

    Svf a, b, c;
    a.setParameters (fc, std::sqrt (0.5), fs);
    b.setParameters (fc, std::sqrt (0.5), fs);
    c.setParameters (fc, 1.4, fs);

    // Butterworth low-pass: -3.01 dB at fc; pre-warping makes this exact at fc.
    REQUIRE_THAT (steadyStateGain ([&] (double x) { return a.process (x).lp; }, fc, fs), WithinRel (std::sqrt (0.5), 0.005));
    // High-pass: -3.01 dB at fc as well.
    REQUIRE_THAT (steadyStateGain ([&] (double x) { return b.process (x).hp; }, fc, fs), WithinRel (std::sqrt (0.5), 0.005));
    // Normalised band-pass: unity at fc for any Q.
    REQUIRE_THAT (steadyStateGain ([&] (double x) { return c.process (x).bpNormalised; }, fc, fs), WithinRel (1.0, 0.005));
}

TEST_CASE ("SVF stays bounded under abrupt coefficient modulation", "[primitives][svf]")
{
    Svf svf;
    std::mt19937 rng (11);
    std::uniform_real_distribution<double> unit (0.0, 1.0);
    double maxOut = 0.0;
    for (int n = 0; n < 200000; ++n)
    {
        if (n % 16 == 0)
            svf.setParameters (20.0 * std::pow (1000.0, unit (rng)), 0.3 + 4.0 * unit (rng), 48000.0);
        const auto o = svf.process (2.0 * unit (rng) - 1.0);
        maxOut = std::max ({ maxOut, std::abs (o.lp), std::abs (o.bpNormalised), std::abs (o.hp) });
        REQUIRE (std::isfinite (o.lp));
    }
    REQUIRE (maxOut < 50.0);
}

TEST_CASE ("Complement-based band removal never boosts, unlike subtracting a low-pass", "[primitives][svf]")
{
    // AVDA masks and the dynamic plosive cut use x - m (x - HP(x)) = (1 - m) x + m HP(x).
    const double fs = 48000.0, fc = 150.0;
    for (double m : { 0.25, 0.5, 0.82, 1.0 })
    {
        for (double f : { 30.0, 80.0, 150.0, 220.0, 300.0, 600.0, 2000.0 })
        {
            Svf a;
            a.setParameters (fc, std::sqrt (0.5), fs);
            const double g = steadyStateGain ([&] (double x) { return x - m * (x - a.process (x).hp); }, f, fs);
            INFO ("m " << m << " f " << f);
            REQUIRE (g <= 1.0 + 1e-3);
        }
    }
    // The naive form x - m LP(x) does boost above the cutoff (the reason for the design above).
    Svf b;
    b.setParameters (fc, std::sqrt (0.5), fs);
    const double naive = steadyStateGain ([&] (double x) { return x - 1.0 * b.process (x).lp; }, 200.0, fs);
    REQUIRE (naive > 1.15);
}

TEST_CASE ("soft-knee gain computer is continuous, monotone and C1", "[primitives][gain]")
{
    const double T = -20.0, R = 4.0, W = 6.0;
    REQUIRE (softKneeGainReduction (-40.0, T, R, W) == 0.0);
    REQUIRE_THAT (softKneeGainReduction (-10.0, T, R, W), WithinAbs ((1.0 - 1.0 / R) * 10.0, 1e-12));
    REQUIRE_THAT (softKneeGainReduction (T, T, R, W), WithinAbs ((1.0 - 1.0 / R) * W / 8.0, 1e-12));

    double prev = 0.0, prevSlope = 0.0;
    const double h = 1e-4;
    for (double x = -40.0; x <= 0.0; x += 0.01)
    {
        const double gr = softKneeGainReduction (x, T, R, W);
        const double slope = (softKneeGainReduction (x + h, T, R, W) - softKneeGainReduction (x - h, T, R, W)) / (2.0 * h);
        REQUIRE (gr >= prev - 1e-12);
        REQUIRE (std::abs (slope - prevSlope) < 0.01); // no jump in slope
        prev = gr;
        prevSlope = slope;
    }

    // Hard knee is the W -> 0 limit.
    REQUIRE (softKneeGainReduction (-20.0, T, R, 0.0) == 0.0);
    REQUIRE_THAT (softKneeGainReduction (-12.0, T, R, 0.0), WithinAbs (6.0, 1e-12));
}

TEST_CASE ("soft budget is identity below the knee and bounded above", "[primitives][gain]")
{
    const double B = 24.0, K = 6.0;
    REQUIRE (softBudget (10.0, B, K) == 10.0);
    REQUIRE (softBudget (100.0, B, K) == B);
    double prev = -1.0;
    for (double z = 0.0; z <= 60.0; z += 0.01)
    {
        const double v = softBudget (z, B, K);
        REQUIRE (v <= B + 1e-12);
        REQUIRE (v >= prev - 1e-12);
        prev = v;
    }
    REQUIRE_THAT (softBudget (B + 0.5 * K, B, K), WithinAbs (B, 1e-12));
}

// Late-reverberation suppression: radix-2 FFT, blind T60 estimator, STFT late-reverb suppressor.
#include "DSP/Spectral/Fft.h"
#include "DSP/Spectral/LateReverbSuppressor.h"
#include "DSP/Spectral/ReverbTimeEstimator.h"
#include "DSP/Spectral/Svf.h"
#include "Support/AllocationCounter.h"
#include "Support/Convolution.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <random>
#include <vector>

using namespace zygote::dsp;
using zygote::test::ScopedAllocationCounter;
using zygote::test::convolve;

namespace
{
using Complex = std::complex<double>;
using Buffer = std::vector<double>;

// ------------------------------------------------------------------------------------------------
//  Reference transforms
// ------------------------------------------------------------------------------------------------
std::vector<Complex> naiveDft (const std::vector<Complex>& x)
{
    const std::size_t n = x.size();
    Buffer c (n), s (n);
    for (std::size_t m = 0; m < n; ++m)
    {
        c[m] = std::cos (2.0 * kPi * (double) m / (double) n);
        s[m] = std::sin (2.0 * kPi * (double) m / (double) n);
    }
    std::vector<Complex> out (n);
    for (std::size_t k = 0; k < n; ++k)
    {
        double re = 0.0, im = 0.0;
        for (std::size_t t = 0; t < n; ++t)
        {
            const std::size_t m = (k * t) % n; // e^(-i theta) = c - i s
            re += x[t].real() * c[m] + x[t].imag() * s[m];
            im += x[t].imag() * c[m] - x[t].real() * s[m];
        }
        out[k] = Complex (re, im);
    }
    return out;
}

template <typename T>
double relativeError (const std::vector<T>& a, const std::vector<T>& b, std::size_t count)
{
    double diff = 0.0, ref = 0.0;
    for (std::size_t i = 0; i < count; ++i)
    {
        diff += std::norm (a[i] - b[i]);
        ref += std::norm (b[i]);
    }
    return std::sqrt (diff / std::max (ref, 1.0e-300));
}

// ------------------------------------------------------------------------------------------------
//  Synthetic rooms and speech-like bursts
// ------------------------------------------------------------------------------------------------
struct BurstSignal
{
    Buffer x;
    std::vector<std::size_t> starts, ends; // sample boundaries of every burst
};

/** Speech-like burst train: 150-300 ms bursts (band-limited noise or harmonic, alternating at
    random), 5 ms raised-cosine edges, RMS -20 +- 3 dBFS, separated by 200-600 ms of silence. */
BurstSignal makeBursts (double fs, double seconds, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> burstSeconds (0.15, 0.30), gapSeconds (0.20, 0.60), levelDb (-23.0, -17.0),
        f0Hz (110.0, 260.0), unit (0.0, 1.0);
    std::normal_distribution<double> gauss (0.0, 1.0);

    BurstSignal s;
    const auto total = (std::size_t) std::lround (seconds * fs);
    const auto fade = (std::size_t) std::lround (0.005 * fs);
    s.x.assign (total, 0.0);
    std::size_t t = (std::size_t) std::lround (0.3 * fs);
    Buffer b;
    for (;;)
    {
        const auto length = (std::size_t) std::lround (burstSeconds (rng) * fs);
        if (t + length >= total)
            break;
        b.assign (length, 0.0);
        if (unit (rng) < 0.5)
        {
            const double f0 = f0Hz (rng);
            double phases[64] {};
            for (double& p : phases)
                p = 2.0 * kPi * unit (rng);
            for (std::size_t i = 0; i < length; ++i)
                for (int k = 1; k < 64 && k * f0 < 4000.0; ++k)
                    b[i] += std::sin (2.0 * kPi * k * f0 * (double) i / fs + phases[k]) / k;
        }
        else
        {
            Svf hp, lp;
            hp.setParameters (250.0, 0.7071, fs);
            lp.setParameters (3500.0, 0.7071, fs);
            for (std::size_t i = 0; i < length; ++i)
                b[i] = lp.process (hp.process (gauss (rng)).hp).lp;
        }
        double sumSq = 0.0;
        for (double v : b)
            sumSq += v * v;
        const double gain = std::pow (10.0, levelDb (rng) / 20.0) / std::sqrt (sumSq / (double) length);
        for (std::size_t i = 0; i < length; ++i)
        {
            double w = 1.0;
            if (i < fade)
                w = 0.5 - 0.5 * std::cos (kPi * (double) i / (double) fade);
            else if (length - 1 - i < fade)
                w = 0.5 - 0.5 * std::cos (kPi * (double) (length - 1 - i) / (double) fade);
            s.x[t + i] = b[i] * gain * w;
        }
        s.starts.push_back (t);
        s.ends.push_back (t + length);
        t += length + (std::size_t) std::lround (gapSeconds (rng) * fs);
    }
    return s;
}

/** Room impulse response: unit direct impulse plus Gaussian noise with the amplitude envelope
    exp(-3 ln 10 t / T60) from 5 ms on, scaled to the requested direct-to-reverberant ratio,
    1.2 T60 long (-72 dB). */
Buffer makeRir (double fs, double t60, double drrDb, unsigned seed)
{
    const auto length = (std::size_t) std::lround (1.2 * t60 * fs);
    const auto onset = (std::size_t) std::lround (0.005 * fs);
    Buffer h (length, 0.0);
    h[0] = 1.0;
    std::mt19937 rng (seed);
    std::normal_distribution<double> gauss (0.0, 1.0);
    const double decayPerSample = 3.0 * std::log (10.0) / (t60 * fs);
    double energy = 0.0;
    for (std::size_t n = onset; n < length; ++n)
    {
        h[n] = gauss (rng) * std::exp (-decayPerSample * (double) n);
        energy += h[n] * h[n];
    }
    const double scale = std::sqrt (std::pow (10.0, -drrDb / 10.0) / energy);
    for (std::size_t n = onset; n < length; ++n)
        h[n] *= scale;
    return h;
}

void addNoise (Buffer& x, double rmsDb, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> gauss (0.0, std::pow (10.0, rmsDb / 20.0));
    for (double& v : x)
        v += gauss (rng);
}

constexpr double kRoomRate = 48000.0;
constexpr double kDrrDb = 0.0;        // voice at the critical distance
constexpr double kNoiseFloorDb = -70.0; // microphone / room noise, RMS dBFS

Buffer reverberant (const BurstSignal& dry, double t60, unsigned seed)
{
    Buffer y = t60 > 0.0 ? convolve (dry.x, makeRir (kRoomRate, t60, kDrrDb, seed)) : dry.x;
    addNoise (y, kNoiseFloorDb, seed + 100u);
    return y;
}

struct Estimate
{
    double t60 = 0.0, confidence = 0.0;
    int decays = 0;
};

Estimate estimate (const Buffer& x, double fs, std::size_t samples)
{
    ReverbTimeEstimator e;
    e.prepare (fs);
    for (std::size_t i = 0; i < samples && i < x.size(); ++i)
        e.push (x[i]);
    return { e.t60Seconds(), e.confidence(), e.decayCount() };
}

struct Suppression
{
    double t60Used = 0.0, gapDropDb = 0.0, burstDropDb = 0.0, gapMeterDb = 0.0;
};

/** Runs the estimator and two suppressors (amount 0 and amount 1, the latter fed with the running
    estimate every 64 samples) over the reverberant signal, then compares the output energies in the
    gaps (from 60 ms after each burst end to the next burst) and inside the bursts (after their first
    20 ms), for the bursts that start after `measureFromSeconds`. Fixed T60 when fixedT60 > 0. */
Suppression measureSuppression (const BurstSignal& dry, const Buffer& wet, double measureFromSeconds, double fixedT60 = 0.0)
{
    const double fs = kRoomRate;
    ReverbTimeEstimator estimator;
    estimator.prepare (fs);
    LateReverbSuppressor off, on;
    off.prepare (fs, 1);
    on.prepare (fs, 1);
    on.setAmount (1.0);
    const auto latency = (std::size_t) on.latencySamples();
    Buffer y0 (wet.size() + latency), y1 (wet.size() + latency), meter (wet.size() + latency);
    for (std::size_t i = 0; i < y0.size(); ++i)
    {
        const double x = i < wet.size() ? wet[i] : 0.0;
        estimator.push (x);
        if (i % 64 == 0)
            on.setT60 (fixedT60 > 0.0 ? fixedT60 : estimator.t60Seconds());
        double a = x, b = x;
        off.process (&a, 1);
        on.process (&b, 1);
        y0[i] = a;
        y1[i] = b;
        meter[i] = on.meanSuppressionDb(); // frame ending at input sample i
    }

    double gap0 = 0.0, gap1 = 0.0, burst0 = 0.0, burst1 = 0.0, meterSum = 0.0, meterCount = 0.0;
    const auto skipBurst = (std::size_t) std::lround (0.020 * fs), skipGap = (std::size_t) std::lround (0.060 * fs);
    for (std::size_t k = 0; k + 1 < dry.starts.size(); ++k)
    {
        if ((double) dry.starts[k] < measureFromSeconds * fs)
            continue;
        for (std::size_t n = dry.starts[k] + skipBurst; n < dry.ends[k]; ++n)
        {
            burst0 += y0[n + latency] * y0[n + latency];
            burst1 += y1[n + latency] * y1[n + latency];
        }
        for (std::size_t n = dry.ends[k] + skipGap; n < dry.starts[k + 1]; ++n)
        {
            gap0 += y0[n + latency] * y0[n + latency];
            gap1 += y1[n + latency] * y1[n + latency];
            meterSum += meter[n];
            meterCount += 1.0;
        }
    }
    return { on.t60Seconds(), 10.0 * std::log10 (gap0 / gap1), 10.0 * std::log10 (burst0 / burst1), meterSum / meterCount };
}

Buffer whiteNoise (std::size_t n, double rms, unsigned seed)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> gauss (0.0, rms);
    Buffer x (n);
    for (double& v : x)
        v = gauss (rng);
    return x;
}
} // namespace

// ================================================================================================
//  FFT
// ================================================================================================
TEST_CASE ("FFT matches a naive DFT and inverts exactly for N = 16 .. 4096", "[dereverb][fft]")
{
    double worstForward = 0.0, worstRoundTrip = 0.0;
    for (int n = Fft::kMinSize; n <= Fft::kMaxSize; n *= 2)
    {
        Fft fft;
        fft.prepare (n);
        REQUIRE (fft.size() == n);

        std::mt19937 rng ((unsigned) n);
        std::uniform_real_distribution<double> d (-1.0, 1.0);
        std::vector<Complex> x ((std::size_t) n);
        for (auto& v : x)
            v = Complex (d (rng), d (rng));

        auto spectrum = x;
        fft.forward (spectrum.data());
        const double forwardError = relativeError (spectrum, naiveDft (x), x.size());
        auto back = spectrum;
        fft.inverse (back.data());
        const double roundTripError = relativeError (back, x, x.size());

        INFO ("N " << n << " forward error " << forwardError << " round trip " << roundTripError);
        CHECK (forwardError < 1.0e-10 * n);
        CHECK (roundTripError < 1.0e-10 * n);
        worstForward = std::max (worstForward, forwardError);
        worstRoundTrip = std::max (worstRoundTrip, roundTripError);
    }
    std::printf ("[dereverb] FFT worst relative error vs naive DFT %.3g, inverse(forward) %.3g\n", worstForward, worstRoundTrip);
}

TEST_CASE ("Real-input FFT helpers agree with the complex transform", "[dereverb][fft]")
{
    double worst = 0.0;
    for (int n = Fft::kMinSize; n <= Fft::kMaxSize; n *= 2)
    {
        Fft fft;
        fft.prepare (n);
        std::mt19937 rng ((unsigned) (3 * n + 1));
        std::uniform_real_distribution<double> d (-1.0, 1.0);
        Buffer x ((std::size_t) n);
        for (auto& v : x)
            v = d (rng);

        std::vector<Complex> full ((std::size_t) n), half ((std::size_t) (n / 2 + 1));
        for (std::size_t i = 0; i < x.size(); ++i)
            full[i] = Complex (x[i], 0.0);
        fft.forward (full.data());
        fft.forwardReal (x.data(), half.data());
        const double spectrumError = relativeError (half, full, half.size());

        Buffer back ((std::size_t) n);
        fft.inverseReal (half.data(), back.data());
        const double roundTripError = relativeError (back, x, x.size());

        INFO ("N " << n << " spectrum error " << spectrumError << " round trip " << roundTripError);
        CHECK (spectrumError < 1.0e-12);
        CHECK (roundTripError < 1.0e-12);
        CHECK (half[0].imag() == 0.0);
        CHECK (half[(std::size_t) (n / 2)].imag() == 0.0);
        worst = std::max ({ worst, spectrumError, roundTripError });
    }
    std::printf ("[dereverb] real FFT helpers worst relative error %.3g\n", worst);
}

TEST_CASE ("FFT sizes are rounded up to powers of two within 16 .. 4096", "[dereverb][fft]")
{
    Fft fft;
    fft.prepare (1000);
    CHECK (fft.size() == 1024);
    fft.prepare (3);
    CHECK (fft.size() == 16);
    fft.prepare (1 << 20);
    CHECK (fft.size() == 4096);
}

TEST_CASE ("Partitioned FFT convolution used by the room tests matches direct convolution", "[dereverb][fft]")
{
    const Buffer x = whiteNoise (9000, 0.3, 21);
    const Buffer h = whiteNoise (5000, 0.1, 22);
    const Buffer y = convolve (x, h);
    double maxError = 0.0;
    for (std::size_t n = 0; n < x.size(); n += 7)
    {
        double ref = 0.0;
        for (std::size_t k = 0; k < h.size() && k <= n; ++k)
            ref += h[k] * x[n - k];
        maxError = std::max (maxError, std::abs (ref - y[n]));
    }
    CHECK (maxError < 1.0e-12);
}

// ================================================================================================
//  Late-reverb suppressor: transparency, real-time safety, robustness
// ================================================================================================
TEST_CASE ("Amount 0 is the input delayed by the documented latency", "[dereverb][suppressor]")
{
    const auto [fs, expectedLatency] = GENERATE (table<double, int> ({ { 44100.0, 512 }, { 48000.0, 512 }, { 96000.0, 1024 }, { 192000.0, 2048 } }));
    LateReverbSuppressor s;
    s.prepare (fs, 2);
    s.setT60 (0.8);
    REQUIRE (s.latencySamples() == expectedLatency);
    REQUIRE (s.frameSize() == expectedLatency);
    REQUIRE (s.hopSize() == expectedLatency / 4);

    const auto n = (std::size_t) std::lround (0.5 * fs);
    const Buffer left = whiteNoise (n, 0.25, 31), right = whiteNoise (n, 0.25, 32);
    const auto latency = (std::size_t) s.latencySamples();
    double maxError = 0.0;
    for (std::size_t i = 0; i < n; ++i)
    {
        const double tone = 0.4 * std::sin (2.0 * kPi * 440.0 * (double) i / fs);
        double frame[2] { left[i] + tone, right[i] - tone };
        s.process (frame, 2);
        const double expectedLeft = i >= latency ? left[i - latency] + 0.4 * std::sin (2.0 * kPi * 440.0 * (double) (i - latency) / fs) : 0.0;
        const double expectedRight = i >= latency ? right[i - latency] - 0.4 * std::sin (2.0 * kPi * 440.0 * (double) (i - latency) / fs) : 0.0;
        maxError = std::max ({ maxError, std::abs (frame[0] - expectedLeft), std::abs (frame[1] - expectedRight) });
    }
    INFO ("fs " << fs << " max error " << maxError);
    CHECK (maxError <= 1.0e-9);
    CHECK (s.meanSuppressionDb() == 0.0);
}

TEST_CASE ("Returning to amount 0 restores the exact identity one frame later", "[dereverb][suppressor]")
{
    const double fs = 48000.0;
    LateReverbSuppressor s;
    s.prepare (fs, 1);
    s.setT60 (0.8);
    s.setAmount (1.0);
    const Buffer x = whiteNoise ((std::size_t) fs, 0.2, 91);
    const auto latency = (std::size_t) s.latencySamples();
    const std::size_t switchAt = x.size() / 2;
    double changedBefore = 0.0, errorAfter = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        if (i == switchAt)
            s.setAmount (0.0);
        double v = x[i];
        s.process (&v, 1);
        const double expected = i >= latency ? x[i - latency] : 0.0;
        if (i >= switchAt + latency)
            errorAfter = std::max (errorAfter, std::abs (v - expected));
        else if (i >= latency && i < switchAt)
            changedBefore = std::max (changedBefore, std::abs (v - expected));
    }
    CHECK (changedBefore > 1.0e-3); // amount 1 did change the signal
    CHECK (errorAfter <= 1.0e-9);
}

TEST_CASE ("Suppressor and estimator do not allocate while processing", "[dereverb][realtime]")
{
    const double fs = 48000.0;
    LateReverbSuppressor s;
    s.prepare (fs, 2);
    s.setAmount (1.0);
    s.setT60 (0.7);
    ReverbTimeEstimator e;
    e.prepare (fs);
    const Buffer x = whiteNoise ((std::size_t) fs, 0.2, 41);

    ScopedAllocationCounter counter;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double gate = (i / 9600) % 2 == 0 ? 1.0 : 0.01; // bursts and quiet gaps
        double frame[2] { x[i] * gate, -x[i] * gate };
        e.push (frame[0]);
        if (i % 64 == 0)
            s.setT60 (e.t60Seconds());
        s.process (frame, 2);
    }
    CHECK (counter.allocations() == 0);
}

TEST_CASE ("Two runs over the same input are identical", "[dereverb][determinism]")
{
    const double fs = 48000.0;
    const BurstSignal dry = makeBursts (fs, 3.0, 51);
    const Buffer wet = convolve (dry.x, makeRir (fs, 0.6, kDrrDb, 52));

    const auto run = [&] (LateReverbSuppressor& s, ReverbTimeEstimator& e)
    {
        Buffer out (wet.size());
        for (std::size_t i = 0; i < wet.size(); ++i)
        {
            double frame[2] { wet[i], 0.5 * wet[i] };
            e.push (wet[i]);
            if (i % 64 == 0)
                s.setT60 (e.t60Seconds());
            s.process (frame, 2);
            out[i] = frame[0] + 3.0 * frame[1];
        }
        return out;
    };

    LateReverbSuppressor s1, s2;
    ReverbTimeEstimator e1, e2;
    for (auto* s : { &s1, &s2 })
    {
        s->prepare (fs, 2);
        s->setAmount (0.8);
    }
    e1.prepare (fs);
    e2.prepare (fs);
    const Buffer a = run (s1, e1);
    const Buffer b = run (s2, e2);
    CHECK (a == b);
    CHECK (e1.t60Seconds() == e2.t60Seconds());

    s1.reset();
    e1.reset();
    CHECK (run (s1, e1) == a);
}

TEST_CASE ("Silence, DC, full-scale noise and invalid samples stay finite", "[dereverb][robustness]")
{
    const double fs = 48000.0;
    const auto n = (std::size_t) (2.0 * fs);
    std::mt19937 rng (61);
    std::uniform_real_distribution<double> fullScale (-1.0, 1.0);

    struct Case
    {
        const char* name;
        Buffer x;
    };
    std::vector<Case> cases;
    cases.push_back ({ "silence", Buffer (n, 0.0) });
    cases.push_back ({ "dc", Buffer (n, 0.5) });
    Buffer noise (n);
    for (double& v : noise)
        v = fullScale (rng);
    cases.push_back ({ "full-scale noise", noise });
    Buffer square (n);
    for (std::size_t i = 0; i < n; ++i)
        square[i] = (i / 2400) % 2 == 0 ? 1.0 : -1.0;
    cases.push_back ({ "full-scale square bursts", square });
    Buffer broken = noise;
    broken[1000] = std::nan ("");
    broken[5000] = INFINITY;
    broken[9000] = -INFINITY;
    cases.push_back ({ "NaN / Inf samples", broken });

    for (const auto& c : cases)
    {
        LateReverbSuppressor s;
        s.prepare (fs, 2);
        s.setAmount (1.0);
        s.setT60 (1.5);
        ReverbTimeEstimator e;
        e.prepare (fs);
        bool finite = true;
        double peak = 0.0, maxMeter = 0.0;
        for (std::size_t i = 0; i < n; ++i)
        {
            double frame[2] { c.x[i], c.x[i] };
            e.push (c.x[i]);
            s.process (frame, 2);
            finite = finite && std::isfinite (frame[0]) && std::isfinite (frame[1]) && std::isfinite (s.meanSuppressionDb());
            peak = std::max (peak, std::abs (frame[0]));
            maxMeter = std::max (maxMeter, s.meanSuppressionDb());
        }
        INFO (c.name << " peak " << peak << " meter " << maxMeter);
        CHECK (finite);
        CHECK (peak < 4.0);
        CHECK (s.meanSuppressionDb() >= 0.0);
        CHECK (maxMeter <= LateReverbSuppressor::kMaxDepthDb + 1.0e-9);
        CHECK (std::isfinite (e.t60Seconds()));
        CHECK (e.t60Seconds() >= ReverbTimeEstimator::kMinT60);
        CHECK (e.t60Seconds() <= ReverbTimeEstimator::kMaxT60);
        CHECK (e.confidence() >= 0.0);
        CHECK (e.confidence() <= 1.0);
    }
}

TEST_CASE ("Estimator holds its default without evidence", "[dereverb][estimator]")
{
    const double fs = 48000.0;
    const auto silent = estimate (Buffer ((std::size_t) (5.0 * fs), 0.0), fs, (std::size_t) (5.0 * fs));
    CHECK (silent.t60 == ReverbTimeEstimator::kDefaultT60);
    CHECK (silent.decays == 0);
    CHECK (silent.confidence == 0.0);

    const auto steady = estimate (whiteNoise ((std::size_t) (5.0 * fs), 0.1, 71), fs, (std::size_t) (5.0 * fs));
    CHECK (steady.t60 == ReverbTimeEstimator::kDefaultT60);
    CHECK (steady.decays == 0);
}

// ================================================================================================
//  Synthetic rooms
// ================================================================================================
TEST_CASE ("Blind T60 estimate is within 20 % after 15 s of speech-like bursts", "[dereverb][estimator]")
{
    const double fs = kRoomRate;
    const BurstSignal dry = makeBursts (fs, 15.0, 7);
    for (double t60 : { 0.3, 0.6, 1.0 })
    {
        const Buffer wet = reverberant (dry, t60, (unsigned) (t60 * 100.0));
        const auto at5 = estimate (wet, fs, (std::size_t) (5.0 * fs));
        const auto at10 = estimate (wet, fs, (std::size_t) (10.0 * fs));
        const auto at15 = estimate (wet, fs, wet.size());
        std::printf ("[dereverb] room T60 %.2f s: estimate %.3f / %.3f / %.3f s after 5 / 10 / 15 s (error %+.1f %%), "
                     "confidence %.2f, decays %d\n",
                     t60, at5.t60, at10.t60, at15.t60, 100.0 * (at15.t60 / t60 - 1.0), at15.confidence, at15.decays);
        INFO ("T60 " << t60 << " estimate " << at15.t60 << " confidence " << at15.confidence << " decays " << at15.decays);
        CHECK (std::abs (at15.t60 / t60 - 1.0) <= 0.20);
        CHECK (at15.decays >= 5);
    }

    const Buffer anechoic = reverberant (dry, 0.0, 9);
    const auto dryEstimate = estimate (anechoic, fs, anechoic.size());
    std::printf ("[dereverb] anechoic bursts: estimate %.3f s, confidence %.2f, decays %d\n", dryEstimate.t60,
                 dryEstimate.confidence, dryEstimate.decays);
    CHECK ((dryEstimate.t60 <= 0.25 || dryEstimate.confidence < 0.25));
}

TEST_CASE ("A close talker does not make the room read dry", "[dereverb][estimator]")
{
    // Talker well inside the critical distance (DRR +12 / +20 dB): the direct sound drops sharply at
    // every offset and the room tail follows 12-20 dB lower. The late slope must still be read.
    const double fs = kRoomRate;
    const BurstSignal dry = makeBursts (fs, 15.0, 7);
    for (double drr : { 12.0, 20.0 })
    {
        Buffer wet = convolve (dry.x, makeRir (fs, 0.6, drr, 61));
        addNoise (wet, kNoiseFloorDb, 161);
        const auto e = estimate (wet, fs, wet.size());
        std::printf ("[dereverb] room T60 0.60 s, DRR %+.0f dB: estimate %.3f s (error %+.1f %%), decays %d\n", drr, e.t60,
                     100.0 * (e.t60 / 0.6 - 1.0), e.decays);
        INFO ("DRR " << drr << " dB: estimate " << e.t60);
        CHECK (std::abs (e.t60 / 0.6 - 1.0) <= 0.30);
    }
}

TEST_CASE ("Late reverb is removed from the gaps while the bursts keep their level", "[dereverb][suppressor]")
{
    const double fs = kRoomRate;
    const BurstSignal dry = makeBursts (fs, 20.0, 8);
    for (double t60 : { 0.3, 0.6, 1.0 })
    {
        const Buffer wet = reverberant (dry, t60, (unsigned) (t60 * 100.0) + 1u);
        const auto r = measureSuppression (dry, wet, 8.0);
        const auto ideal = measureSuppression (dry, wet, 8.0, t60);
        std::printf ("[dereverb] room T60 %.2f s, amount 1, estimated T60 %.3f s: gaps -%.2f dB, bursts -%.2f dB, "
                     "mean meter in gaps %.1f dB (true T60: gaps -%.2f dB, bursts -%.2f dB)\n",
                     t60, r.t60Used, r.gapDropDb, r.burstDropDb, r.gapMeterDb, ideal.gapDropDb, ideal.burstDropDb);
        if (t60 == 0.6)
        {
            INFO ("gap drop " << r.gapDropDb << " dB, burst drop " << r.burstDropDb << " dB");
            CHECK (r.gapDropDb >= 6.0);
            CHECK (r.burstDropDb <= 2.0);
            CHECK (r.gapMeterDb >= 6.0);
        }
        CHECK (r.burstDropDb >= 0.0);
    }
}

TEST_CASE ("Steady sound is attenuated by about 1 - exp(-2 delta T_l)", "[dereverb][suppressor]")
{
    const double fs = 48000.0;
    const auto n = (std::size_t) (4.0 * fs);
    const Buffer x = whiteNoise (n, 0.1, 81);
    for (double t60 : { 0.3, 0.6, 1.0 })
    {
        LateReverbSuppressor s;
        s.prepare (fs, 1);
        s.setAmount (1.0);
        s.setT60 (t60);
        double in = 0.0, out = 0.0;
        const auto latency = (std::size_t) s.latencySamples();
        for (std::size_t i = 0; i < n; ++i)
        {
            double v = x[i];
            s.process (&v, 1);
            if (i >= n / 2)
            {
                in += x[i - latency] * x[i - latency];
                out += v * v;
            }
        }
        const double measured = 10.0 * std::log10 (in / out);
        const double delta = 3.0 * std::log (10.0) / t60;
        const double predicted = -20.0 * std::log10 (1.0 - std::exp (-2.0 * delta * s.lateStartSeconds()));
        std::printf ("[dereverb] steady noise, T60 %.2f s: attenuation %.2f dB (model %.2f dB)\n", t60, measured, predicted);
        CHECK (std::abs (measured - predicted) < 1.0);
    }
}

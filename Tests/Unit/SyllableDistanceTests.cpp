// H syllable-synchronous gain, I distance compensation, lookahead (docs/DSP_MATHEMATICS.md 11-13).
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/AVDA/DistanceCompensator.h"
#include "DSP/AVDA/SyllableLeveler.h"
#include "Support/AllocationCounter.h"
#include "Support/TestSignals.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <algorithm>
#include <cmath>
#include <numeric>
#include <random>
#include <vector>

using namespace zygote::dsp;
using namespace zygote::test;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kFs = 48000.0;
constexpr double kSylS = 0.16;
constexpr double kGapS = 0.09;

Signal noiseFloor (std::size_t n, unsigned seed, double rmsDb)
{
    std::mt19937 rng (seed);
    std::normal_distribution<double> d (0.0, dbAmp (rmsDb));
    Signal s (n);
    for (auto& v : s)
        v = (float) d (rng);
    return s;
}

/** Vowel burst with raised-cosine onset (15 ms) and offset (25 ms): a syllable nucleus. */
Signal syllable (double peakDb, double f0, double seconds = kSylS)
{
    auto s = vowel (kFs, seconds, f0, peakDb);
    const int n = (int) s.size(), att = (int) (0.015 * kFs), rel = (int) (0.025 * kFs);
    for (int i = 0; i < n; ++i)
    {
        double g = 1.0;
        if (i < att)
            g = 0.5 - 0.5 * std::cos (kPi * i / att);
        else if (i > n - rel)
            g = 0.5 - 0.5 * std::cos (kPi * (n - i) / rel);
        s[(std::size_t) i] = (float) (s[(std::size_t) i] * g);
    }
    return s;
}

struct Train
{
    Signal signal;
    std::vector<std::size_t> starts;
};

/** Syllables with the given peak levels separated by gaps, over a noise floor. */
Train syllableTrain (const std::vector<double>& levelsDb, double floorDb = -70.0, double tailS = 0.5, unsigned seed = 7)
{
    Train t;
    t.signal = silence (kFs, 0.3);
    double f0 = 150.0;
    for (double level : levelsDb)
    {
        t.starts.push_back (t.signal.size());
        const auto syl = syllable (level, f0);
        t.signal.insert (t.signal.end(), syl.begin(), syl.end());
        const auto gap = silence (kFs, kGapS);
        t.signal.insert (t.signal.end(), gap.begin(), gap.end());
        f0 = (f0 > 160.0) ? 140.0 : f0 + 8.0; // mild intonation
    }
    const auto tail = silence (kFs, tailS);
    t.signal.insert (t.signal.end(), tail.begin(), tail.end());
    const auto floorNoise = noiseFloor (t.signal.size(), seed, floorDb);
    for (std::size_t i = 0; i < t.signal.size(); ++i)
        t.signal[i] += floorNoise[i];
    return t;
}

struct Rendered
{
    std::vector<Signal> out;
    std::vector<float> tel;
};

Rendered render (const std::vector<Signal>& in, const AvdaParameters& p, int blockSize = 512, unsigned randomSeed = 0)
{
    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (kFs, 4096, (int) in.size());
    Rendered r { in, std::vector<float> (in[0].size() * kTelNumColumns) };
    std::mt19937 rng (randomSeed);
    std::uniform_int_distribution<int> dist (1, 3000);
    const int total = (int) in[0].size();
    for (int offset = 0; offset < total;)
    {
        const int len = std::min (total - offset, randomSeed != 0 ? dist (rng) : blockSize);
        float* ptrs[2] = { r.out[0].data() + offset, in.size() > 1 ? r.out[1].data() + offset : nullptr };
        proc.process (ptrs, (int) in.size(), len, r.tel.data() + (std::size_t) offset * kTelNumColumns);
        offset += len;
    }
    return r;
}

float tel (const Rendered& r, std::size_t n, int column) { return r.tel[n * kTelNumColumns + (std::size_t) column]; }

double rmsDb (const Signal& s, std::size_t from, std::size_t to)
{
    double acc = 0.0;
    for (std::size_t i = from; i < to; ++i)
        acc += (double) s[i] * s[i];
    return 10.0 * std::log10 (std::max (acc / (double) (to - from), 1e-20));
}

/** Everything but the engine under test is neutral: no leveling (ratio 1), no peak control,
    no split-band cuts, no masks, no lift, no release memory or freeze. */
AvdaParameters isolated()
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
    return p;
}

AvdaParameters syllableOnly()
{
    AvdaParameters p = isolated();
    p.syllable = 1.0;
    p.syllableTarget = 0.5;
    p.syllableMaxBoostDb = 12.0;
    p.syllableMaxCutDb = 12.0;
    p.syllableToleranceDb = 0.0;
    p.syllableSpeedMs = 10.0;
    return p;
}

/** Output level of each syllable's core (75 ms after onset to 30 ms before its end): at zero
    latency the gain of a weak syllable is still converging during the first ~70 ms (boosts wait
    for a mature estimate, 25 ms, then the 10 ms transition). */
std::vector<double> coreLevels (const Signal& s, const std::vector<std::size_t>& starts, std::size_t shift = 0,
                                double fromS = 0.075)
{
    std::vector<double> v;
    for (auto st : starts)
        v.push_back (rmsDb (s, st + shift + (std::size_t) (fromS * kFs), st + shift + (std::size_t) ((kSylS - 0.030) * kFs)));
    return v;
}

/** Largest change of the syllable gain over [from, to] seconds of each syllable (output-aligned). */
float maxGainVariation (const Rendered& r, const std::vector<std::size_t>& starts, std::size_t firstSyllable,
                        std::size_t shift, double fromS, double toS)
{
    float worst = 0.0f;
    for (std::size_t k = firstSyllable; k < starts.size(); ++k)
    {
        float mn = 1e9f, mx = -1e9f;
        for (auto i = starts[k] + shift + (std::size_t) (fromS * kFs); i < starts[k] + shift + (std::size_t) (toS * kFs); ++i)
        {
            mn = std::min (mn, tel (r, i, kTelSyllableGain));
            mx = std::max (mx, tel (r, i, kTelSyllableGain));
        }
        worst = std::max (worst, mx - mn);
    }
    return worst;
}

double spread (const std::vector<double>& v, std::size_t from)
{
    const auto [mn, mx] = std::minmax_element (v.begin() + (std::ptrdiff_t) from, v.end());
    return *mx - *mn;
}
} // namespace

//==================================================================================================
TEST_CASE ("Syllable engine: alternating stress converges to one level instead of swapping", "[syllable]")
{
    // Direct engine test on idealised trajectories (no filters): 30 syllables alternating 12 dB.
    SyllableLeveler eng;
    eng.prepare (kFs);
    SyllableLeveler::Config cfg;
    cfg.amount = 1.0;
    cfg.maxBoostDb = cfg.maxCutDb = 12.0;
    cfg.toleranceDb = 0.0;
    cfg.transitionS = 0.005;

    std::vector<double> settledGain;
    const int up = (int) (0.010 * kFs), hold = (int) (0.120 * kFs), down = (int) (0.010 * kFs), gap = (int) (0.080 * kFs);
    for (int k = 0; k < 30; ++k)
    {
        const double level = (k % 2 == 0) ? -12.0 : -24.0;
        double gainAtCore = 0.0;
        for (int i = 0; i < up + hold + down + gap; ++i)
        {
            double v = -80.0;
            if (i < up)
                v = -80.0 + (level + 80.0) * i / up;
            else if (i < up + hold)
                v = level;
            else if (i < up + hold + down)
                v = level - (level + 80.0) * (i - up - hold) / down;
            const double g = eng.process ({ v, v + 2.0, 1.0, -90.0, true, 0.0, 0.0 }, cfg);
            if (i == up + hold - 1)
                gainAtCore = g;
        }
        settledGain.push_back (level + gainAtCore);
    }
    REQUIRE (eng.syllableCount() == 30);
    // After the robust estimate has converged, strong and weak syllables meet near the middle.
    for (std::size_t k = 16; k < settledGain.size(); ++k)
        CHECK_THAT (settledGain[k], WithinAbs (-18.0, 1.5));
    CHECK_THAT (eng.typicalLevelDb() - 2.0, WithinAbs (-18.0, 1.0));
}

TEST_CASE ("Syllable-synchronous gain equalises strong and weak syllables", "[syllable]")
{
    std::vector<double> levels;
    for (int k = 0; k < 24; ++k)
        levels.push_back ((k % 2 == 0) ? -12.0 : -24.0);
    const auto train = syllableTrain (levels);
    const auto r = render ({ train.signal }, syllableOnly());

    const auto in = coreLevels (train.signal, train.starts);
    const auto out = coreLevels (r.out[0], train.starts);
    INFO ("input spread " << spread (in, 12) << " dB, output spread " << spread (out, 12) << " dB");
    CHECK (spread (in, 12) > 11.0);
    CHECK (spread (out, 12) < 2.5);

    // One gain per syllable: constant over the nucleus core.
    CHECK (maxGainVariation (r, train.starts, 12, 0, 0.075, 0.130) < 0.3f);
    // Back to 0 dB in the final pause.
    CHECK (std::abs (tel (r, r.out[0].size() - 1, kTelSyllableGain)) < 0.05f);
}

TEST_CASE ("With 40 ms lookahead the syllable gain is in place as the nucleus reaches the output", "[syllable][lookahead]")
{
    std::vector<double> levels;
    for (int k = 0; k < 24; ++k)
        levels.push_back ((k % 2 == 0) ? -12.0 : -24.0);
    const auto train = syllableTrain (levels);
    auto p = syllableOnly();
    p.lookaheadMs = 40.0;
    const auto r = render ({ train.signal }, p);
    const auto d = (std::size_t) std::lround (0.040 * kFs);
    // Output-aligned: the syllable that entered at start appears at start + d.
    CHECK (maxGainVariation (r, train.starts, 12, d, 0.030, 0.100) < 0.3f);
    const auto out = coreLevels (r.out[0], train.starts, d, 0.030);
    INFO ("output spread from 30 ms into each syllable: " << spread (out, 12) << " dB");
    CHECK (spread (out, 12) < 2.5);
}

TEST_CASE ("Syllable target chooses the direction: strong down to weak, or weak up to strong", "[syllable]")
{
    std::vector<double> levels;
    for (int k = 0; k < 24; ++k)
        levels.push_back ((k % 2 == 0) ? -12.0 : -24.0);
    const auto train = syllableTrain (levels);
    const auto in = coreLevels (train.signal, train.starts);

    auto meanGain = [&] (const std::vector<double>& out, int parity)
    {
        double acc = 0.0;
        int n = 0;
        for (std::size_t k = 12; k < out.size(); ++k)
            if ((int) (k % 2) == parity)
            {
                acc += out[k] - in[k];
                ++n;
            }
        return acc / n;
    };

    SECTION ("Target 0, cuts only: strong syllables come down, weak ones stay")
    {
        auto p = syllableOnly();
        p.syllableTarget = 0.0;
        p.syllableMaxBoostDb = 0.0;
        const auto out = coreLevels (render ({ train.signal }, p).out[0], train.starts);
        CHECK (meanGain (out, 0) < -9.0);
        CHECK (meanGain (out, 1) > -3.0);
        CHECK (meanGain (out, 1) <= 0.05);
    }
    SECTION ("Target 100 %, boosts only: weak syllables come up, strong ones stay")
    {
        auto p = syllableOnly();
        p.syllableTarget = 1.0;
        p.syllableMaxCutDb = 0.0;
        const auto out = coreLevels (render ({ train.signal }, p).out[0], train.starts);
        CHECK (meanGain (out, 1) > 9.0);
        CHECK (meanGain (out, 0) < 3.0);
        CHECK (meanGain (out, 0) >= -0.05);
    }
}

TEST_CASE ("Syllable tolerance keeps small, natural stress contrast", "[syllable]")
{
    std::vector<double> levels;
    for (int k = 0; k < 24; ++k)
        levels.push_back ((k % 2 == 0) ? -15.0 : -18.0);
    const auto train = syllableTrain (levels);
    const auto in = coreLevels (train.signal, train.starts);

    auto p = syllableOnly();
    p.syllableToleranceDb = 3.0;
    const auto kept = coreLevels (render ({ train.signal }, p).out[0], train.starts);
    CHECK_THAT (spread (kept, 12), WithinAbs (spread (in, 12), 0.6));

    p.syllableToleranceDb = 0.0;
    const auto levelled = coreLevels (render ({ train.signal }, p).out[0], train.starts);
    CHECK (spread (levelled, 12) < 1.2);
}

TEST_CASE ("Syllables close to the noise floor are never boosted", "[syllable][safety]")
{
    std::vector<double> levels;
    for (int k = 0; k < 24; ++k)
        levels.push_back ((k % 2 == 0) ? -12.0 : -32.0);
    const auto train = syllableTrain (levels, -50.0); // weak syllables less than 20 dB above the floor
    const auto r = render ({ train.signal }, syllableOnly());
    for (std::size_t k = 12; k < train.starts.size(); k += 2)
    {
        const auto weak = train.starts[k + 1];
        for (auto i = weak; i < weak + (std::size_t) (kSylS * kFs); ++i)
            REQUIRE (tel (r, i, kTelSyllableGain) <= 0.05f);
    }
}

TEST_CASE ("Applied gain equals the telemetry with the H and I engines active", "[syllable][distance]")
{
    std::vector<double> levels;
    for (int k = 0; k < 20; ++k)
        levels.push_back ((k % 3 == 0) ? -10.0 : -20.0);
    const auto train = syllableTrain (levels);
    auto p = syllableOnly();
    p.distance = 1.0;
    const auto r = render ({ train.signal }, p);
    double worst = 0.0;
    for (std::size_t i = 0; i < train.signal.size(); ++i)
    {
        if (std::abs (train.signal[i]) < 1.0e-3f)
            continue;
        const double expected = train.signal[i] * dbAmp (tel (r, i, kTelTotalGain));
        worst = std::max (worst, std::abs (r.out[0][i] - expected) / std::abs (expected));
    }
    CHECK (worst < 1.0e-4);
}

//==================================================================================================
namespace
{
/** Speech-like stream: syllables with natural level jitter (+-2 dB), short gaps, and a 0.45 s
    phrase pause about every 1.2 s (pauses are what reveal the noise floor to the SNR guards). */
Signal stream (double seconds, double levelDb, unsigned seed, double tiltDb = 0.0, double f0Semitones = 0.0)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> jitter (-2.0, 2.0);
    std::uniform_real_distribution<double> pause (0.06, 0.14);
    Signal s;
    double f0 = 140.0, phrase = 0.0;
    const double f0Scale = std::pow (2.0, f0Semitones / 12.0);
    while ((double) s.size() < seconds * kFs)
    {
        const auto syl = syllable (levelDb + jitter (rng), f0 * f0Scale);
        s.insert (s.end(), syl.begin(), syl.end());
        const double g = (phrase > 1.2) ? 0.45 : pause (rng);
        phrase = (phrase > 1.2) ? 0.0 : phrase + kSylS + g;
        const auto gap = silence (kFs, g);
        s.insert (s.end(), gap.begin(), gap.end());
        f0 = (f0 > 165.0) ? 135.0 : f0 + 6.0;
    }
    s.resize ((std::size_t) (seconds * kFs));
    if (tiltDb != 0.0)
    {
        // Lower vocal effort: high frequencies fall by tiltDb more than the low ones
        // (low shelf +tiltDb at 1 kHz, then -tiltDb overall: LF unchanged, HF -tiltDb).
        LowShelf shelf;
        shelf.setParameters (1000.0, 0.7071, tiltDb, kFs);
        const double g = dbAmp (-tiltDb);
        for (auto& v : s)
            v = (float) (g * shelf.process (v));
    }
    return s;
}

/** Mean power of s over the samples where the reference (the input) is above -60 dBFS: the
    syllables, not the gaps. The same sample set is used for input and output, so a gain cannot
    change which samples are counted. */
double voicedLevel (const Signal& s, const Signal& ref, std::size_t from, std::size_t to)
{
    double acc = 0.0;
    std::size_t n = 0;
    for (auto i = from; i < to; ++i)
        if (std::abs (ref[i]) > 1.0e-3f)
        {
            acc += (double) s[i] * s[i];
            ++n;
        }
    return 10.0 * std::log10 (acc / (double) std::max<std::size_t> (n, 1));
}

AvdaParameters distanceOnly()
{
    AvdaParameters p = isolated();
    p.distance = 1.0;
    p.distanceMaxGainDb = 18.0;
    p.distanceResponseS = 0.5;
    p.distanceGuard = 0.75;
    return p;
}
} // namespace

TEST_CASE ("Distance compensation restores a voice that moved away", "[distance]")
{
    const auto close = stream (5.0, -12.0, 11);
    const auto far = stream (6.0, -24.0, 12); // same spectrum, 12 dB lower (4x the distance)
    auto x = concat ({ close, far });
    const auto fl = noiseFloor (x.size(), 13, -75.0);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] += fl[i];
    const auto r = render ({ x }, distanceOnly());

    const auto c0 = (std::size_t) (2.0 * kFs), c1 = (std::size_t) (5.0 * kFs);
    const auto f0 = (std::size_t) (8.0 * kFs), f1 = (std::size_t) (11.0 * kFs);
    const double inDiff = voicedLevel (x, x, c0, c1) - voicedLevel (x, x, f0, f1);
    const double outDiff = voicedLevel (r.out[0], x, c0, c1) - voicedLevel (r.out[0], x, f0, f1);
    INFO ("input close-far " << inDiff << " dB, output close-far " << outDiff << " dB");
    CHECK (inDiff > 11.0);
    CHECK (std::abs (outDiff) < 3.0);
    CHECK (tel (r, f1 - 1, kTelDistanceEffort) < 0.3f);
}

TEST_CASE ("Distance compensation leaves most of a vocal-effort drop alone", "[distance]")
{
    const auto loud = stream (5.0, -12.0, 21);
    // 10 dB softer and 5 dB darker: lower vocal effort, with the spectral balance changing by
    // 0.5 dB per dB of level (middle of the 0.4-0.7 dB/dB alpha-ratio slope in the literature).
    const auto soft = stream (6.0, -22.0, 22, 5.0);
    auto x = concat ({ loud, soft });
    const auto r = render ({ x }, distanceOnly());

    const auto c0 = (std::size_t) (2.0 * kFs), c1 = (std::size_t) (5.0 * kFs);
    const auto s0 = (std::size_t) (8.0 * kFs), s1 = (std::size_t) (11.0 * kFs);
    const double inDiff = voicedLevel (x, x, c0, c1) - voicedLevel (x, x, s0, s1);
    const double outDiff = voicedLevel (r.out[0], x, c0, c1) - voicedLevel (r.out[0], x, s0, s1);
    // The softer passage is recognised as effort; once the references have accepted it as the new
    // normal (v0.3: faster with vowel-normalised cues) the evidence returns to 0, so the test looks
    // at its peak during the passage.
    float peakEvidence = 0.0f;
    for (std::size_t i = (std::size_t) (5.0 * kFs); i < s1; ++i)
        peakEvidence = std::max (peakEvidence, tel (r, i, kTelDistanceEffort));
    INFO ("input loud-soft " << inDiff << " dB, output loud-soft " << outDiff << " dB, peak effort evidence " << peakEvidence);
    CHECK (outDiff > 0.6 * inDiff);
    CHECK (peakEvidence > 0.6f);

    auto p = distanceOnly();
    p.distanceGuard = 0.0; // no protection: behaves as a plain upward leveler towards the reference
    const auto plain = render ({ x }, p);
    const double plainDiff = voicedLevel (plain.out[0], x, c0, c1) - voicedLevel (plain.out[0], x, s0, s1);
    CHECK (plainDiff < outDiff - 4.0);
}

TEST_CASE ("Distance gain holds through pauses and respects the noise margin", "[distance][safety]")
{
    SECTION ("hold")
    {
        auto x = concat ({ stream (4.0, -12.0, 31), stream (5.0, -24.0, 32), silence (kFs, 2.0) });
        const auto fl = noiseFloor (x.size(), 33, -80.0);
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] += fl[i];
        const auto r = render ({ x }, distanceOnly());
        const auto pauseStart = (std::size_t) (9.3 * kFs);
        CHECK (tel (r, pauseStart, kTelDistanceGain) > 6.0f);
        CHECK_THAT (tel (r, x.size() - 1, kTelDistanceGain), WithinAbs (tel (r, pauseStart, kTelDistanceGain), 0.1));
    }
    SECTION ("noise margin")
    {
        auto x = concat ({ stream (4.0, -12.0, 41), stream (5.0, -34.0, 42) });
        const auto fl = noiseFloor (x.size(), 43, -48.0); // the far voice is less than 12 dB above the floor
        for (std::size_t i = 0; i < x.size(); ++i)
            x[i] += fl[i];
        const auto r = render ({ x }, distanceOnly());
        float worst = 0.0f;
        for (auto i = (std::size_t) (4.5 * kFs); i < x.size(); ++i)
            worst = std::max (worst, tel (r, i, kTelDistanceGain));
        CHECK (worst < 0.5f);
    }
}

TEST_CASE ("Learning the close reference pins it", "[distance]")
{
    AvdaProcessor proc;
    auto p = distanceOnly();
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    auto close = stream (3.0, -12.0, 51), far = stream (5.0, -24.0, 52);
    float* ptr[1] = { close.data() };
    proc.process (ptr, 1, (int) close.size());
    REQUIRE (proc.learnDistanceReference());
    const double learned = proc.getDistanceCompensator().levelReferenceDb();
    ptr[0] = far.data();
    proc.process (ptr, 1, (int) far.size());
    CHECK (proc.getDistanceCompensator().isPinned());
    CHECK (proc.getDistanceCompensator().levelReferenceDb() == learned);
    CHECK (proc.getDistanceCompensator().gainDb() > 8.0);

    proc.restoreDistanceReference (-30.0, -32.0, 0.0, 10.0, 5.0);
    CHECK (proc.getDistanceCompensator().levelReferenceDb() == -30.0);
    proc.releaseDistanceReference();
    CHECK_FALSE (proc.getDistanceCompensator().isPinned());
}

//==================================================================================================
TEST_CASE ("Lookahead reports its latency and delays every path alike", "[lookahead]")
{
    const double ms = GENERATE (5.0, 10.0, 40.0);
    const int d = (int) std::lround (ms * 1.0e-3 * kFs);
    auto p = modeDefaults (AvdaMode::Studio);
    p.lookaheadMs = ms;

    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    REQUIRE (proc.getLatencySamples() == d);

    const auto train = syllableTrain ({ -20.0, -26.0, -18.0 });
    SECTION ("neutral processing (Amount 0) is a pure delay")
    {
        p.amount = 0.0;
        const auto r = render ({ train.signal }, p);
        for (std::size_t i = 0; i < train.signal.size(); ++i)
            REQUIRE (r.out[0][i] == (i < (std::size_t) d ? 0.0f : train.signal[i - (std::size_t) d]));
    }
    SECTION ("bypass is the same pure delay")
    {
        p.bypass = true;
        const auto r = render ({ train.signal }, p);
        for (std::size_t i = 0; i < train.signal.size(); ++i)
            REQUIRE (r.out[0][i] == (i < (std::size_t) d ? 0.0f : train.signal[i - (std::size_t) d]));
    }
}

TEST_CASE ("Lookahead places the gain reduction before the onset reaches the output", "[lookahead]")
{
    // A loud vowel after silence: without lookahead the first milliseconds pass before the
    // leveler reacts; with 20 ms the reduction is already in place.
    auto x = concat ({ silence (kFs, 0.5), vowel (kFs, 0.5, 150.0, -3.0) });
    auto p = modeDefaults (AvdaMode::Studio);
    p.thresholdDb = -30.0;
    const auto plain = render ({ x }, p);
    p.lookaheadMs = 20.0;
    const auto ahead = render ({ x }, p);
    const auto onset = (std::size_t) (0.5 * kFs);
    const auto d = (std::size_t) std::lround (0.020 * kFs);
    double peakPlain = 0.0, peakAhead = 0.0;
    for (std::size_t i = 0; i < (std::size_t) (0.010 * kFs); ++i)
    {
        peakPlain = std::max (peakPlain, (double) std::abs (plain.out[0][onset + i]));
        peakAhead = std::max (peakAhead, (double) std::abs (ahead.out[0][onset + d + i]));
    }
    INFO ("onset peak without lookahead " << 20.0 * std::log10 (peakPlain) << " dBFS, with 20 ms "
          << 20.0 * std::log10 (peakAhead) << " dBFS");
    CHECK (20.0 * std::log10 (peakAhead / peakPlain) < -1.5);
}

TEST_CASE ("Changing the lookahead while playing is click-free", "[lookahead][smoothing]")
{
    const auto x = vowel (kFs, 1.0, 150.0, -12.0);
    double maxStepIn = 0.0;
    for (std::size_t i = 1; i < x.size(); ++i)
        maxStepIn = std::max (maxStepIn, (double) std::abs (x[i] - x[i - 1]));

    AvdaProcessor proc;
    auto p = isolated();
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    auto y = x;
    for (std::size_t offset = 0; offset < y.size(); offset += 480)
    {
        if (offset == 24000)
        {
            p.lookaheadMs = 20.0;
            proc.setParameters (p);
        }
        float* ptr[1] = { y.data() + offset };
        proc.process (ptr, 1, 480);
    }
    double maxStepOut = 0.0;
    for (std::size_t i = 24001; i < y.size(); ++i)
        maxStepOut = std::max (maxStepOut, (double) std::abs (y[i] - y[i - 1]));
    CHECK (maxStepOut < 1.5 * maxStepIn);
    CHECK (proc.getLatencySamples() == 960);
}

TEST_CASE ("All v0.2 engines together: block-size invariant and allocation-free", "[realtime][syllable][distance][lookahead]")
{
    auto p = modeDefaults (AvdaMode::Broadcast);
    p.syllable = 0.8;
    p.distance = 0.8;
    p.proximityRestore = 0.5;
    p.lookaheadMs = 20.0;
    p.autoGain = true;
    const auto l = concat ({ stream (3.0, -14.0, 61), stream (3.0, -26.0, 62) });
    const auto rr = concat ({ stream (3.0, -15.0, 63), stream (3.0, -25.0, 64) });
    const auto ref = render ({ l, rr }, p, 512);
    const auto one = render ({ l, rr }, p, 1);
    const auto rnd = render ({ l, rr }, p, 0, 99);
    REQUIRE (ref.out == one.out);
    REQUIRE (ref.out == rnd.out);
    REQUIRE (ref.tel == rnd.tel);

    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (kFs, 512, 2);
    auto a = l, b = rr;
    std::vector<float> telemetry (480 * kTelNumColumns);
    zygote::test::ScopedAllocationCounter counter;
    for (std::size_t offset = 0; offset + 480 <= a.size(); offset += 480)
    {
        float* ptrs[2] = { a.data() + offset, b.data() + offset };
        proc.setParameters (p);
        proc.process (ptrs, 2, 480, telemetry.data());
        if (offset == 48000)
            proc.learnDistanceReference();
    }
    REQUIRE (counter.allocations() == 0);
}






TEST_CASE ("A lower pitch with a level drop is read as effort (speech), not in the Singing mode", "[distance][pitch]")
{
    // 10 dB softer, same spectral tilt, pitch 2.5 semitones lower: only the pitch says "effort".
    const auto normal = stream (5.0, -12.0, 71);
    const auto soft = stream (6.0, -22.0, 72, 0.0, -2.5);
    auto x = concat ({ normal, soft });
    const auto fl = noiseFloor (x.size(), 73, -75.0);
    for (std::size_t i = 0; i < x.size(); ++i)
        x[i] += fl[i];
    const auto c0 = (std::size_t) (2.0 * kFs), c1 = (std::size_t) (5.0 * kFs);
    const auto s0 = (std::size_t) (8.0 * kFs), s1 = (std::size_t) (11.0 * kFs);
    const double inDiff = voicedLevel (x, x, c0, c1) - voicedLevel (x, x, s0, s1);

    const auto speech = render ({ x }, distanceOnly());
    const double speechDiff = voicedLevel (speech.out[0], x, c0, c1) - voicedLevel (speech.out[0], x, s0, s1);
    auto sung = distanceOnly();
    sung.mode = AvdaMode::Singing; // pitch follows the melody: the pitch cue is off
    const auto singing = render ({ x }, sung);
    const double singingDiff = voicedLevel (singing.out[0], x, c0, c1) - voicedLevel (singing.out[0], x, s0, s1);
    INFO ("input " << inDiff << " dB, speech output " << speechDiff << " dB, singing output " << singingDiff << " dB");
    CHECK (speechDiff > 0.6 * inDiff);
    CHECK (singingDiff < speechDiff - 3.0);
    CHECK (tel (speech, s1 - 1, kTelDistanceEffort) > 0.6f);
}

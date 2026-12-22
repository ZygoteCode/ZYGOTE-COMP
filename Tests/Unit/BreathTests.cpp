// Breath control (docs/DSP_MATHEMATICS.md section 14).
#include "DSP/AVDA/AvdaProcessor.h"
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

struct Span
{
    std::size_t from, to;
};

struct Material
{
    Signal signal;
    std::vector<Span> vowels, breaths, sibilants;
    Span whisper { 0, 0 };
};

void fade (Signal& s, double seconds)
{
    const int n = (int) s.size(), f = std::min (n / 2, (int) (seconds * kFs));
    for (int i = 0; i < f; ++i)
    {
        const double g = 0.5 - 0.5 * std::cos (kPi * i / f);
        s[(std::size_t) i] = (float) (s[(std::size_t) i] * g);
        s[(std::size_t) (n - 1 - i)] = (float) (s[(std::size_t) (n - 1 - i)] * g);
    }
}

void append (Signal& dst, const Signal& src, std::vector<Span>* spans = nullptr)
{
    if (spans != nullptr)
        spans->push_back ({ dst.size(), dst.size() + src.size() });
    dst.insert (dst.end(), src.begin(), src.end());
}

/** Phrases of voiced syllables (peaks -12 dBFS), an /s/-like sibilant inside each phrase, and a
    breath (broadband noise about 18 dB below the vowels, 400 ms, 60 ms fades) in each pause;
    optionally a long whisper-like aperiodic passage at the end. Noise floor -70 dBFS. (A breath
    made of narrow-band noise reads as periodic to the pitch tracker and is left alone: the
    detector errs on the side of not touching sound it cannot call aperiodic.) */
Material material (bool withWhisper)
{
    Material m;
    m.signal = silence (kFs, 0.4);
    unsigned seed = 11;
    for (int phrase = 0; phrase < 8; ++phrase)
    {
        double f0 = 135.0;
        for (int syl = 0; syl < 6; ++syl)
        {
            auto v = vowel (kFs, 0.16, f0, -12.0 - (syl % 2) * 3.0);
            fade (v, 0.02);
            append (m.signal, v, &m.vowels);
            append (m.signal, silence (kFs, 0.05));
            if (syl == 2)
            {
                auto s = bandNoise (kFs, 0.12, 6500.0, 1.5, -30.0, seed++);
                fade (s, 0.015);
                append (m.signal, s, &m.sibilants);
                append (m.signal, silence (kFs, 0.04));
            }
            f0 += 6.0;
        }
        append (m.signal, silence (kFs, 0.15));
        auto b = bandNoise (kFs, 0.40, 1200.0, 0.3, -33.0, seed++);
        fade (b, 0.06);
        append (m.signal, b, &m.breaths);
        append (m.signal, silence (kFs, 0.15));
    }
    if (withWhisper)
    {
        auto w = bandNoise (kFs, 2.5, 1500.0, 0.3, -33.0, seed++);
        fade (w, 0.05);
        m.whisper = { m.signal.size(), m.signal.size() + w.size() };
        append (m.signal, w);
        append (m.signal, silence (kFs, 0.3));
    }
    std::mt19937 rng (3);
    std::normal_distribution<double> nd (0.0, dbAmp (-70.0));
    for (auto& v : m.signal)
        v += (float) nd (rng);
    return m;
}

/** Neutral processing apart from the stage under test. */
AvdaParameters neutral()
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

Signal render (const Signal& in, const AvdaParameters& p)
{
    AvdaProcessor proc;
    proc.setParameters (p);
    proc.prepare (kFs, 512, 1);
    Signal out = in;
    for (std::size_t offset = 0; offset < out.size(); offset += 512)
    {
        float* ptr = out.data() + offset;
        proc.process (&ptr, 1, (int) std::min<std::size_t> (512, out.size() - offset), nullptr);
    }
    const auto latency = (std::size_t) std::lround (p.lookaheadMs * 1.0e-3 * kFs);
    out.erase (out.begin(), out.begin() + (std::ptrdiff_t) latency); // re-align
    out.resize (in.size(), 0.0f);
    return out;
}

double energyDb (const Signal& s, const std::vector<Span>& spans)
{
    double acc = 0.0;
    std::size_t n = 0;
    for (const auto& sp : spans)
        for (std::size_t i = sp.from; i < std::min (sp.to, s.size()); ++i)
        {
            acc += (double) s[i] * s[i];
            ++n;
        }
    return 10.0 * std::log10 (std::max (acc / (double) std::max<std::size_t> (n, 1), 1e-20));
}

double changeDb (const Signal& in, const Signal& out, const std::vector<Span>& spans)
{
    return energyDb (out, spans) - energyDb (in, spans);
}
} // namespace

TEST_CASE ("Breath control lowers breaths and leaves vowels and sibilants alone", "[breath]")
{
    const auto m = material (false);
    // The first phrase only establishes the talker's vowel level.
    const std::vector<Span> breaths (m.breaths.begin() + 1, m.breaths.end());

    for (double lookaheadMs : { 0.0, 20.0, 40.0 })
    {
        auto p = neutral();
        p.breathDb = 12.0;
        p.lookaheadMs = lookaheadMs;
        const auto out = render (m.signal, p);
        const double dBreath = changeDb (m.signal, out, breaths);
        const double dVowel = changeDb (m.signal, out, m.vowels);
        const double dSib = changeDb (m.signal, out, m.sibilants);
        INFO ("lookahead " << lookaheadMs << " ms: breaths " << dBreath << " dB, vowels " << dVowel << " dB, sibilants " << dSib << " dB");
        CHECK (dBreath < -6.0);
        CHECK (std::abs (dVowel) < 0.2);
        CHECK (dSib > -0.5);
    }
}

TEST_CASE ("A long aperiodic passage is not treated as a breath", "[breath]")
{
    const auto m = material (true);
    auto p = neutral();
    p.breathDb = 12.0;
    p.lookaheadMs = 20.0;
    const auto out = render (m.signal, p);
    const std::size_t half = (m.whisper.from + m.whisper.to) / 2;
    const double dLate = changeDb (m.signal, out, { { half, m.whisper.to - (std::size_t) (0.1 * kFs) } });
    INFO ("second half of a 2.5 s whisper-like passage: " << dLate << " dB");
    CHECK (dLate > -1.0);
}

TEST_CASE ("Breath control follows the global Amount and stays exact at Amount 0", "[breath]")
{
    const auto m = material (false);
    auto p = neutral();
    p.breathDb = 20.0;
    p.amount = 0.0;
    const auto out = render (m.signal, p);
    CHECK (out == m.signal);

    p.amount = 0.5;
    const auto half = render (m.signal, p);
    p.amount = 1.0;
    const auto full = render (m.signal, p);
    const std::vector<Span> breaths (m.breaths.begin() + 1, m.breaths.end());
    // Amount scales the attenuation in dB (energy weighting makes the change not exactly half).
    CHECK (changeDb (m.signal, half, breaths) > changeDb (m.signal, full, breaths) + 2.0);
}

TEST_CASE ("A fricative glued to a vowel is not a breath; the same sound after a pause is", "[breath][v0.4]")
{
    using zygote::dsp::BreathControl;
    BreathControl b;
    const double fs = 48000.0;
    b.prepare (fs);
    const double vowel = -20.0, floor = -70.0;
    auto run = [&] (double seconds, double periodicity, double st, double body, double hi) {
        double maxConf = 0.0;
        for (int i = 0; i < (int) (seconds * fs); ++i)
        {
            b.process ({ true, st, vowel, floor, periodicity, body, hi, 0.0 }, 12.0);
            maxConf = std::max (maxConf, b.confidence());
        }
        return maxConf;
    };
    run (0.5, 0.9, vowel, vowel - 3.0, vowel - 15.0);                                  // a vowel
    const double glued = run (0.3, 0.2, vowel - 15.0, vowel - 15.0, vowel - 18.0);     // a long fricative right after it
    run (0.3, 0.2, floor + 1.0, floor - 5.0, floor - 5.0);                             // a pause
    const double breath = run (0.3, 0.2, vowel - 15.0, vowel - 15.0, vowel - 18.0);    // the same sound, now a breath
    REQUIRE (glued == 0.0);
    REQUIRE (breath > 0.5);
}

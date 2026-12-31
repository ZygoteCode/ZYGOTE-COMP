// The assistant (v0.5): what the audio thread keeps, what is measured, and what the proposals promise.
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Assistant/Assistant.h"
#include "DSP/Assistant/VoiceCapture.h"
#include "Support/AllocationCounter.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <numbers>
#include <random>
#include <thread>

using namespace zygote::dsp;
using Catch::Matchers::WithinAbs;
namespace test = zygote::test;

namespace
{
/** A vowel-like voice in phrases of 1.2 s: 4 syllables a second, every phrase with its own level, pauses of 0.3 s, a little noise. */
std::vector<float> makeVoice (double seconds, double fs, const std::vector<double>& phraseDb, double noise = 0.0003)
{
    std::vector<float> x ((std::size_t) (seconds * fs));
    std::mt19937 rng (3);
    std::uniform_real_distribution<double> uniform (-1.0, 1.0);
    double phase = 0.0;
    for (std::size_t i = 0; i < x.size(); ++i)
    {
        const double t = (double) i / fs, inPhrase = std::fmod (t, 1.5), syllable = std::fmod (inPhrase, 0.25);
        const auto phrase = (std::size_t) (t / 1.5) % phraseDb.size();
        phase += 2.0 * std::numbers::pi * (150.0 + 12.0 * std::sin (2.0 * std::numbers::pi * 0.7 * t)) / fs;
        double v = 0.0;
        if (inPhrase < 1.2)
        {
            for (int k = 1; k <= 24; ++k)
                v += std::sin (k * phase) / k;
            v *= 0.12 * std::pow (10.0, phraseDb[phrase] / 20.0) * std::min ({ 1.0, syllable / 0.03, std::max (0.0, (0.22 - syllable) / 0.03) });
        }
        x[i] = (float) (v + noise * uniform (rng));
    }
    return x;
}

const Assistant::Parallel kAlone = [] (int count, const std::function<void (int)>& body) {
    for (int i = 0; i < count; ++i)
        body (i);
};
const Assistant::Parallel kFour = [] (int count, const std::function<void (int)>& body) {
    std::atomic<int> next { 0 };
    std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t)
        pool.emplace_back ([&] {
            for (int i; (i = next++) < count;)
                body (i);
        });
    for (auto& t : pool)
        t.join();
};
constexpr int kSmall = 4; // amounts tried for each kind
const std::atomic<bool> kGo { false };

bool sameSettings (const AvdaParameters& a, const AvdaParameters& b)
{
    return a.thresholdDb == b.thresholdDb && a.ratio == b.ratio && a.attackMs == b.attackMs && a.releaseMs == b.releaseMs && a.syllable == b.syllable
           && a.phraseMemory == b.phraseMemory && a.loudness == b.loudness && a.peakCeilingDb == b.peakCeilingDb && a.breathDb == b.breathDb
           && a.deEssDb == b.deEssDb && a.outputGainDb == b.outputGainDb && a.distance == b.distance;
}
} // namespace

TEST_CASE ("VoiceCapture keeps the voice and its short pauses, whatever the block size", "[assistant]")
{
    const double fs = 1000.0; // one sample per millisecond, to count easily
    const int block = GENERATE (1, 7, 64, 100);
    // 0.5 s of nothing, 1 s of voice, 0.4 s of pause (kept), 1 s of voice, 3 s of pause (0.7 s kept), voice to the end.
    auto isVoice = [] (int i) { return (i >= 500 && i < 1500) || (i >= 1900 && i < 2900) || i >= 5900; };
    VoiceCapture c (fs, 1, 6.0);
    std::vector<float> in (9000);
    for (int i = 0; i < (int) in.size(); ++i)
        in[(std::size_t) i] = (float) i;
    for (int at = 0; at < (int) in.size(); at += block)
    {
        const int n = std::min (block, (int) in.size() - at);
        const float* p[1] = { in.data() + at };
        const test::ScopedAllocationCounter counter;
        c.offer (p, 1, n);
        c.keep (isVoice (at + n - 1), n);
        REQUIRE (counter.allocations() == 0);
    }
    REQUIRE (c.isFull());
    REQUIRE (c.written() == 6000);
    REQUIRE_THAT (c.secondsHeard(), WithinAbs (9.0, 1e-9));
    REQUIRE (c.secondsOfSilence() == 0.0);
    // In order, nothing from before the first voice, one cut of about 2.3 s.
    const float* y = c.channel (0);
    REQUIRE (y[0] > 499.0f - (float) block);
    REQUIRE (y[0] <= 500.0f);
    int cuts = 0;
    double missing = 0.0;
    for (int i = 1; i < c.written(); ++i)
        if (y[i] != y[i - 1] + 1.0f)
        {
            ++cuts;
            missing = y[i] - y[i - 1] - 1.0f;
        }
    REQUIRE (cuts == 1);
    REQUIRE_THAT (missing, WithinAbs (2300.0, 2.0 * block));
}

TEST_CASE ("VoiceCapture: a mono input fills one channel, a stereo input two", "[assistant]")
{
    std::vector<float> l (480, 0.25f), r (480, -0.5f);
    const float* p[2] = { l.data(), r.data() };
    VoiceCapture stereo (48000.0, 2, 1.0), mono (48000.0, 1, 1.0);
    stereo.offer (p, 2, 480);
    stereo.keep (true, 480);
    mono.offer (p, 1, 480);
    mono.keep (true, 480);
    REQUIRE (stereo.numChannels() == 2);
    REQUIRE (stereo.channel (1)[100] == -0.5f);
    REQUIRE (mono.numChannels() == 1);
    REQUIRE (mono.channel (0)[100] == 0.25f);
    REQUIRE_THAT (mono.secondsKept(), WithinAbs (0.01, 1e-9));
}

TEST_CASE ("Assistant: phrases of different loudness get proposals that even them out at the present loudness", "[assistant]")
{
    const double fs = 48000.0;
    const auto x = makeVoice (9.0, fs, { 0.0, -9.0, -3.0, -11.0 });
    const float* p[1] = { x.data() };
    auto mine = modeDefaults (AvdaMode::Studio);
    mine.outputGainDb = 2.0;
    mine.lookaheadMs = 20.0;
    mine.truePeak = true;
    mine.truePeakCeilingDb = -2.0;
    mine.noiseGuard = 0.7;
    mine.syllableContext = 7;
    Assistant a;
    a.prepare (p, 1, (int) x.size(), fs, mine);
    REQUIRE (a.run (kFour, kGo, kSmall));
    REQUIRE (a.progress() == 1.0);
    REQUIRE (a.diagnosis().enoughVoice);
    REQUIRE (a.diagnosis().phraseRangeDb > 6.0);
    REQUIRE (a.untouched().spreadDb > 3.0);
    REQUIRE (a.untouched().pumping == 0.0);

    int made = 0;
    for (int kind = 0; kind < Assistant::kNumKinds; ++kind)
    {
        const auto& q = a.proposals()[(std::size_t) kind];
        if (! q.valid)
        {
            REQUIRE_FALSE (q.note.empty());
            continue;
        }
        ++made;
        INFO (Assistant::kindName (kind));
        CHECK (q.measures.spreadDb < a.untouched().spreadDb - 0.5);
        // What the session is made of stays: latency, ceiling, target, mode, everything that is not searched.
        CHECK (q.parameters.lookaheadMs == 20.0);
        CHECK (q.parameters.truePeak);
        CHECK (q.parameters.truePeakCeilingDb == -2.0);
        CHECK (q.parameters.loudnessTarget == 0);
        CHECK (q.parameters.noiseGuard == 0.7);
        CHECK (q.parameters.syllableContext == 7);
        CHECK (q.parameters.mode == AvdaMode::Studio);
        // The numbers belong to the settings, and the loudness is the one the user had.
        auto again = q.parameters;
        again.truePeak = false;
        again.lookaheadMs = 0.0;
        const auto m = a.measure (again);
        CHECK_THAT (m.spreadDb, WithinAbs (q.measures.spreadDb, 0.05));
        CHECK_THAT (m.loudnessLufs, WithinAbs (a.current().loudnessLufs + 2.0, 0.15));
    }
    REQUIRE (made >= 1);
}

TEST_CASE ("Assistant: the same recording gives the same answer, on one thread or on four", "[assistant]")
{
    const double fs = 48000.0;
    const auto x = makeVoice (7.5, fs, { 0.0, -8.0, -2.0 });
    const float* p[2] = { x.data(), x.data() }; // the same on both sides counts as one
    const auto mine = modeDefaults (AvdaMode::Singing);
    Assistant one, four;
    one.prepare (p, 1, (int) x.size(), fs, mine);
    four.prepare (p, 2, (int) x.size(), fs, mine);
    std::thread other ([&] { one.run (kAlone, kGo, 3); });
    four.run (kFour, kGo, 3);
    other.join();
    for (int kind = 0; kind < Assistant::kNumKinds; ++kind)
    {
        const auto &a = one.proposals()[(std::size_t) kind], &b = four.proposals()[(std::size_t) kind];
        REQUIRE (a.valid == b.valid);
        REQUIRE (sameSettings (a.parameters, b.parameters));
        REQUIRE (a.measures.spreadDb == b.measures.spreadDb);
    }
    REQUIRE (one.diagnosis().lines == four.diagnosis().lines);
}

TEST_CASE ("Assistant: a voice that is even already is left alone", "[assistant]")
{
    const double fs = 48000.0;
    const auto x = makeVoice (9.0, fs, { 0.0 });
    const float* p[1] = { x.data() };
    Assistant a;
    a.prepare (p, 1, (int) x.size(), fs, modeDefaults (AvdaMode::Studio));
    REQUIRE (a.run (kFour, kGo, 3));
    REQUIRE (a.untouched().spreadDb < 1.0);
    REQUIRE_FALSE (a.proposals()[Assistant::Natural].valid);
    REQUIRE_FALSE (a.proposals()[Assistant::Even].valid);
    REQUIRE (a.diagnosis().lines.front().find ("already even") != std::string::npos);
}

TEST_CASE ("Assistant: too little voice, a clipped recording, a cancelled run", "[assistant]")
{
    const double fs = 48000.0;
    SECTION ("too little voice")
    {
        std::vector<float> x ((std::size_t) (8.0 * fs));
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> uniform (-0.001f, 0.001f);
        for (auto& v : x)
            v = uniform (rng);
        const float* p[1] = { x.data() };
        Assistant a;
        a.prepare (p, 1, (int) x.size(), fs, {});
        REQUIRE (a.run (kAlone, kGo, kSmall));
        REQUIRE_FALSE (a.diagnosis().enoughVoice);
        REQUIRE (a.diagnosis().lines.size() == 1);
        for (const auto& q : a.proposals())
            REQUIRE_FALSE (q.valid);
    }
    SECTION ("clipped")
    {
        auto x = makeVoice (6.0, fs, { 0.0 });
        for (auto& v : x)
            v = std::clamp (12.0f * v, -1.0f, 1.0f);
        const float* p[1] = { x.data() };
        Assistant a;
        a.prepare (p, 1, (int) x.size(), fs, {});
        a.listen();
        REQUIRE (a.diagnosis().clipped);
    }
    SECTION ("cancelled")
    {
        const auto x = makeVoice (6.0, fs, { 0.0, -6.0 });
        const float* p[1] = { x.data() };
        Assistant a;
        a.prepare (p, 1, (int) x.size(), fs, {});
        const std::atomic<bool> stop { true };
        REQUIRE_FALSE (a.run (kAlone, stop, kSmall));
    }
}

TEST_CASE ("Assistant: pumping counts what the voice does not explain", "[assistant]")
{
    const double fs = 48000.0;
    const auto x = makeVoice (9.0, fs, { 0.0, -9.0, -3.0, -11.0 });
    const float* p[1] = { x.data() };
    Assistant a;
    a.prepare (p, 1, (int) x.size(), fs, modeDefaults (AvdaMode::Studio));
    a.listen();
    auto light = modeDefaults (AvdaMode::Studio), heavy = light;
    light.ratio = 2.0;
    light.thresholdDb = -20.0;
    heavy.ratio = 12.0;
    heavy.thresholdDb = -45.0;
    heavy.releaseMs = 60.0;
    heavy.phraseMemory = 0.0;
    const auto l = a.measure (light), h = a.measure (heavy);
    REQUIRE (l.valid);
    REQUIRE (h.valid);
    CHECK (h.pumping > 2.0 * l.pumping);
    CHECK (h.spreadDb < l.spreadDb);
    CHECK (h.liftDb > l.liftDb);
    CHECK (h.meanReductionDb > l.meanReductionDb + 5.0);
    // A plain gain is no processing.
    auto gain = modeDefaults (AvdaMode::Studio);
    gain.amount = 0.0;
    gain.outputGainDb = 6.0;
    const auto g = a.measure (gain);
    CHECK_THAT (g.pumping, WithinAbs (0.0, 1e-9));
}

TEST_CASE ("Assistant: 96 kHz is brought to 48 kHz and gives nearly the same measures", "[assistant]")
{
    const auto lo = makeVoice (7.5, 48000.0, { 0.0, -8.0, -2.0 }, 0.0), hi = makeVoice (7.5, 96000.0, { 0.0, -8.0, -2.0 }, 0.0);
    const float *p[1] = { lo.data() }, *q[1] = { hi.data() };
    const auto settings = modeDefaults (AvdaMode::Studio);
    Assistant a, b;
    a.prepare (p, 1, (int) lo.size(), 48000.0, settings);
    b.prepare (q, 1, (int) hi.size(), 96000.0, settings);
    a.listen();
    b.listen();
    const auto x = a.measure (settings), y = b.measure (settings);
    CHECK_THAT (x.spreadDb, WithinAbs (y.spreadDb, 0.1));
    CHECK_THAT (x.loudnessLufs, WithinAbs (y.loudnessLufs, 0.1));
    CHECK_THAT (x.meanReductionDb, WithinAbs (y.meanReductionDb, 0.2));
}

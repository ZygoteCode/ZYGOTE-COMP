// READ TAKE (v0.5): rows and store, the archive in the session, the solver, and the engine playing a take it has read.
#include "DSP/AVDA/AvdaProcessor.h"
#include "DSP/Meters/LoudnessMeter.h"
#include "DSP/Take/TakeArchive.h"
#include "DSP/Take/TakeStore.h"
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
constexpr double kFs = 48000.0;

/** One phrase: four syllables of a voice whose level and tone can be set (dark: dB taken off above 3 kHz). */
test::Signal phrase (double fs, double level, double dark = 0.0, double f0 = 140.0)
{
    test::Signal s;
    for (int k = 0; k < 4; ++k)
    {
        const int n = (int) (0.26 * fs), f = (int) (0.02 * fs);
        for (int i = 0; i < n; ++i)
        {
            const double t = i / fs;
            double v = 0.0;
            for (int h = 1; h * f0 < 7500.0; ++h)
                v += std::sin (2.0 * kPi * f0 * h * t) / std::pow (h, 1.1) * (h * f0 > 3000.0 ? test::dbAmp (-dark) : 1.0);
            const double e = std::min ({ 1.0, (double) i / f, (double) (n - 1 - i) / f });
            s.push_back ((float) (0.4 * test::dbAmp (level) * e * v));
        }
        const auto gap = test::silence (fs, 0.05);
        s.insert (s.end(), gap.begin(), gap.end());
    }
    const auto pause = test::silence (fs, 0.45);
    s.insert (s.end(), pause.begin(), pause.end());
    return s;
}

test::Signal room (test::Signal s, double noiseDb = -78.0)
{
    std::mt19937 rng (5);
    std::normal_distribution<double> d (0.0, test::dbAmp (noiseDb));
    for (auto& x : s)
        x += (float) d (rng);
    return s;
}

/** Phrases of the given levels, 1.7 s each. */
test::Signal song (double fs, std::initializer_list<double> levels)
{
    test::Signal s;
    for (double l : levels)
    {
        const auto p = phrase (fs, l);
        s.insert (s.end(), p.begin(), p.end());
    }
    return room (std::move (s));
}

struct Played
{
    std::vector<float> out, telemetry;
    [[nodiscard]] double at (double seconds, double fs, TelemetryColumn c) const
    {
        return telemetry[(std::size_t) (seconds * fs) * kTelNumColumns + (std::size_t) c];
    }
};

TakeStore readTake (const AvdaParameters& p, const std::vector<float>& in, double fs, std::int64_t start = 0, int block = 512)
{
    AvdaProcessor avda;
    avda.setParameters (p);
    avda.prepare (fs, 4096, 1);
    TakeQueue queue (8192);
    TakeStore store;
    store.beginReading (TakeSettings::from (p), (int) std::lround (0.010 * fs), fs);
    avda.setTakeQueue (&queue);
    auto copy = in;
    for (std::size_t i = 0; i < copy.size(); i += (std::size_t) block)
    {
        const int n = (int) std::min<std::size_t> ((std::size_t) block, copy.size() - i);
        float* ch[1] = { copy.data() + i };
        avda.setTransport (true, start + (std::int64_t) i);
        avda.process (ch, 1, n);
        for (TakeRow r; queue.pop (r);)
            store.add (r);
    }
    REQUIRE_FALSE (queue.takeOverflow());
    return store;
}

Played play (const AvdaParameters& p, const std::vector<float>& in, double fs, const TakePlan* plan, std::int64_t start = 0, int block = 512,
             std::size_t from = 0)
{
    AvdaProcessor avda;
    avda.setParameters (p);
    avda.prepare (fs, 4096, 1);
    avda.setTakePlan (plan);
    Played r;
    r.out.assign (in.begin() + (std::ptrdiff_t) from, in.end());
    r.telemetry.assign (r.out.size() * kTelNumColumns, 0.0f);
    std::mt19937 rng (4);
    for (std::size_t i = 0; i < r.out.size();)
    {
        const int n = (int) std::min<std::size_t> (block > 0 ? (std::size_t) block : 1 + rng() % 900, r.out.size() - i);
        float* ch[1] = { r.out.data() + i };
        avda.setTransport (true, start + (std::int64_t) (from + i));
        avda.process (ch, 1, n, r.telemetry.data() + i * kTelNumColumns);
        i += (std::size_t) n;
    }
    return r;
}

double integrated (const std::vector<float>& s, double fs)
{
    LoudnessMeter m;
    m.prepare (fs, 1);
    for (float x : s)
    {
        const double f[1] = { x };
        m.push (f, 1);
    }
    return m.integratedLufs();
}

AvdaParameters settings (double loudness, int target, double distance = 0.0)
{
    auto p = modeDefaults (AvdaMode::Studio);
    p.loudness = loudness;
    p.loudnessTarget = target;
    p.distance = distance;
    return p;
}
} // namespace

TEST_CASE ("Take queue passes rows in order and says when it was too small", "[take]")
{
    TakeQueue q (4);
    TakeRow r;
    for (int i = 0; i < 5; ++i)
    {
        r.inputTick = i;
        CHECK (q.push (r) == (i < 3));
    }
    CHECK (q.takeOverflow());
    CHECK_FALSE (q.takeOverflow());
    for (int i = 0; i < 3; ++i)
    {
        REQUIRE (q.pop (r));
        CHECK (r.inputTick == i);
    }
    CHECK_FALSE (q.pop (r));
}

TEST_CASE ("Take store puts rows at their place, before and after what it has", "[take]")
{
    TakeStore s;
    s.beginReading ({}, 480, kFs);
    TakeRow r;
    for (std::int64_t t : { 100, 101, 99, 105 })
    {
        r.inputTick = r.powerTick = r.loudnessTick = t;
        r.in.inputDb = (float) -t;
        s.add (r);
    }
    CHECK (s.firstTick() == 99);
    REQUIRE (s.all().size() == 7);
    CHECK (s.all()[0].in.inputDb == -99.0f);
    CHECK (s.all()[6].in.inputDb == -105.0f);
    CHECK_FALSE (s.all()[4].hasInput);
    CHECK_THAT (s.secondsRead(), WithinAbs (0.04, 1.0e-12));
    r.inputTick = r.powerTick = r.loudnessTick = 99 + TakeStore::kMaxTicks + 5;
    s.add (r); // out of reach: ignored
    CHECK (s.all().size() == 7);
}

TEST_CASE ("Take archive gives back what was written, and refuses what is not a take", "[take]")
{
    auto p = settings (0.7, 3, 0.6);
    p.truePeak = true;
    const auto take = readTake (p, song (kFs, { -14, -20, -26 }), kFs, 48000 * 60);
    const auto bytes = TakeArchive::write (take);
    TakeStore back;
    REQUIRE (TakeArchive::read (bytes.data(), bytes.size(), back));
    REQUIRE (back.all().size() == take.all().size());
    CHECK (back.firstTick() == take.firstTick());
    CHECK (back.tickSamples() == 480);
    CHECK (back.allReadings() == take.allReadings());
    for (std::size_t i = 0; i < take.all().size(); ++i)
    {
        const auto &a = take.all()[i], &b = back.all()[i];
        REQUIRE_THAT (b.in.inputDb, WithinAbs (a.in.inputDb, 0.0051));
        REQUIRE_THAT (b.out.loudnessDb, WithinAbs (a.out.loudnessDb, 0.0051));
        REQUIRE_THAT (b.in.tiltDb, WithinAbs (a.in.tiltDb, 0.0051));
        REQUIRE_THAT (b.in.voiceDb, WithinAbs (std::max (a.in.voiceDb, -127.5f), 0.26));
        REQUIRE (b.in.usable == a.in.usable);
        REQUIRE (b.hasOutput == a.hasOutput);
        REQUIRE (std::isfinite (b.in.semitones) == std::isfinite (a.in.semitones));
        if (std::isfinite (a.in.semitones))
            REQUIRE_THAT (b.in.semitones, WithinAbs (a.in.semitones, 0.126));
    }
    // The gains worked out from the copy are those of the original, to a tenth of a dB.
    const auto now = TakeSettings::from (p);
    const auto x = take.solve (now), y = back.solve (now);
    for (std::size_t i = 0; i < x->deliveryDb.size(); ++i)
    {
        REQUIRE_THAT (y->deliveryDb[i], WithinAbs (x->deliveryDb[i], 0.1));
        REQUIRE_THAT (y->distanceDb[i], WithinAbs (x->distanceDb[i], 0.1));
    }

    TakeStore none;
    CHECK_FALSE (TakeArchive::read (nullptr, 0, none));
    CHECK_FALSE (TakeArchive::read (bytes.data(), bytes.size() / 2, none));
    CHECK (none.isEmpty());
    auto broken = bytes;
    broken[0] ^= 0xff;
    CHECK_FALSE (TakeArchive::read (broken.data(), broken.size(), none));
}

TEST_CASE ("A take that was read has its gain from the first syllable and lands on the target", "[take][avda]")
{
    const double fs = GENERATE (44100.0, 48000.0, 96000.0);
    const auto in = song (fs, { -24, -14, -18, -28, -13, -24, -16, -26, -14, -20 });
    auto p = settings (1.0, 3);
    p.truePeak = true;
    const auto plan = readTake (p, in, fs).solve (TakeSettings::from (p));
    REQUIRE (plan->hasDelivery);
    const auto known = play (p, in, fs, plan.get());
    const auto unknown = play (p, in, fs, nullptr);

    // Loudness of each phrase at the output: all alike, the first included.
    std::vector<double> levels;
    for (int k = 0; k < 10; ++k)
    {
        const auto a = known.out.begin() + (std::ptrdiff_t) (k * 1.69 * fs), b = a + (std::ptrdiff_t) (1.2 * fs);
        double s = 0.0;
        for (auto i = a; i < b; ++i)
            s += (double) *i * *i;
        levels.push_back (powerToDb (s / (double) (b - a)));
    }
    const auto [lo, hi] = std::minmax_element (levels.begin(), levels.end());
    INFO ("phrases " << *lo << " .. " << *hi);
    CHECK (*hi - *lo < 3.0);                 // 15 dB at the input
    CHECK_THAT (integrated (known.out, fs), WithinAbs (-16.0, 0.5));
    // The gain of the first phrase does not change while it sounds.
    CHECK_THAT (known.at (0.05, fs, kTelTargetGain), WithinAbs (known.at (1.0, fs, kTelTargetGain), 0.05));
    CHECK (std::abs (unknown.at (0.05, fs, kTelTargetGain) - known.at (0.05, fs, kTelTargetGain)) > 3.0);
}

TEST_CASE ("Read takes: block sizes, places on the timeline, no allocation", "[take][avda][realtime]")
{
    const auto in = song (kFs, { -20, -14, -28, -16 });
    auto p = settings (0.8, 3, 1.0);
    p.lookaheadMs = 20.0;
    p.truePeak = true;
    const std::int64_t start = 48000 * 33 + 123;
    const auto store = readTake (p, in, kFs, start);
    const auto plan = store.solve (TakeSettings::from (p));
    const auto reference = play (p, in, kFs, plan.get(), start);
    for (int block : { 37, 4096, 0 })
        CHECK (play (p, in, kFs, plan.get(), start, block).out == reference.out);
    // Read with other block sizes: the same take.
    const auto again = readTake (p, in, kFs, start, 100).solve (TakeSettings::from (p));
    CHECK (again->deliveryDb == plan->deliveryDb);
    CHECK (again->distanceDb == plan->distanceDb);

    AvdaProcessor avda;
    avda.setParameters (p);
    avda.prepare (kFs, 512, 1);
    TakeQueue queue (4096);
    auto out = in;
    test::ScopedAllocationCounter counter;
    avda.setTakePlan (plan.get());
    avda.setTakeQueue (&queue);
    for (std::size_t i = 0; i + 512 <= out.size(); i += 512)
    {
        float* ch[1] = { out.data() + i };
        avda.setTransport (true, start + (std::int64_t) i);
        avda.process (ch, 1, 512);
    }
    CHECK (counter.allocations() == 0);
}

TEST_CASE ("Playback from the middle of a read take has the gains of that place", "[take][avda]")
{
    const auto in = song (kFs, { -14, -26, -15, -28, -14, -20 });
    const auto p = settings (1.0, 3);
    const auto plan = readTake (p, in, kFs).solve (TakeSettings::from (p));
    const auto whole = play (p, in, kFs, plan.get());
    const std::size_t from = (std::size_t) (5.07 * kFs) / 480 * 480; // the fourth phrase
    const auto part = play (p, in, kFs, plan.get(), 0, 512, from);
    const double t = (double) from / kFs;
    for (double s : { 0.02, 0.3, 0.9, 2.0 })
        CHECK_THAT (part.at (s, kFs, kTelTargetGain), WithinAbs (whole.at (t + s, kFs, kTelTargetGain), 1.0e-4));
}

TEST_CASE ("A read take is left as soon as other audio plays there; a clip turned up is the same audio", "[take][avda]")
{
    const auto in = song (kFs, { -14, -26, -15, -28, -14, -20 });
    const auto p = settings (1.0, 3);
    const auto plan = readTake (p, in, kFs).solve (TakeSettings::from (p));

    AvdaProcessor avda;
    auto run = [&] (std::vector<float> s) {
        avda.setParameters (p);
        avda.prepare (kFs, 512, 1);
        avda.setTakePlan (plan.get());
        int used = 0, blocks = 0;
        for (std::size_t i = 0; i + 480 <= s.size(); i += 480, ++blocks)
        {
            float* ch[1] = { s.data() + i };
            avda.setTransport (true, (std::int64_t) i);
            avda.process (ch, 1, 480);
            used += avda.isTakeInUse() ? 1 : 0;
        }
        return (double) used / blocks;
    };
    CHECK (run (in) == 1.0);
    auto louder = in;
    for (auto& x : louder)
        x *= 1.5f;
    CHECK (run (louder) == 1.0);
    // Another performance: pauses and phrases elsewhere.
    auto other = song (kFs, { -20, -20, -20, -20, -20, -20 });
    other.erase (other.begin(), other.begin() + (std::ptrdiff_t) (0.8 * kFs));
    CHECK (run (other) < 0.35);
}

TEST_CASE ("A plan that comes or goes in mid-sound does not make the gain jump", "[take][avda]")
{
    const auto in = room (test::vowel (kFs, 6.0, 140.0, -20.0));
    const auto p = settings (1.0, 3);
    const auto plan = readTake (p, in, kFs).solve (TakeSettings::from (p));
    AvdaProcessor avda;
    avda.setParameters (p);
    avda.prepare (kFs, 480, 1);
    std::vector<float> tel ((std::size_t) 480 * kTelNumColumns);
    auto s = in;
    double last = 0.0, jump = 0.0;
    for (int b = 0; (std::size_t) (b + 1) * 480 <= s.size(); ++b)
    {
        float* ch[1] = { s.data() + b * 480 };
        avda.setTransport (true, (std::int64_t) b * 480);
        avda.setTakePlan ((b / 100) % 2 == 1 ? plan.get() : nullptr);
        avda.process (ch, 1, 480, tel.data());
        for (int i = 0; i < 480; ++i)
        {
            const double g = tel[(std::size_t) i * kTelNumColumns + kTelTargetGain];
            if (b > 0)
                jump = std::max (jump, std::abs (g - last));
            last = g;
        }
    }
    INFO ("largest step from one sample to the next " << jump << " dB");
    CHECK (jump < 0.06);
}

TEST_CASE ("Settings changed after the reading are taken into account", "[take][avda]")
{
    const auto in = song (kFs, { -14, -22, -16, -24, -15, -20, -14, -18 });
    const auto read = settings (0.0, 0);
    auto now = settings (0.8, 3);
    now.thresholdDb = -38.0;
    now.ratio = 4.0;
    now.inputGainDb = 3.0;
    now.outputGainDb = -2.0;
    now.truePeak = true;
    const auto plan = readTake (read, in, kFs).solve (TakeSettings::from (now));
    CHECK_THAT (integrated (play (now, in, kFs, plan.get()).out, kFs), WithinAbs (-16.0, 1.0));
}

TEST_CASE ("Read takes: a distant phrase is lifted from its first syllable, a softer voice is not", "[take][avda][distance]")
{
    test::Signal s;
    for (int k = 0; k < 14; ++k)
    {
        const bool far = k >= 6 && k < 8, soft = k >= 10 && k < 12;
        const auto p = phrase (kFs, far || soft ? -24.0 : -14.0, soft ? 8.0 : 0.0);
        s.insert (s.end(), p.begin(), p.end());
    }
    const auto in = room (std::move (s));
    const auto p = settings (0.0, 0, 1.0);
    const auto plan = readTake (p, in, kFs).solve (TakeSettings::from (p));
    REQUIRE (plan->hasDistance);
    const auto known = play (p, in, kFs, plan.get());
    const auto live = play (p, in, kFs, nullptr);
    const double farStart = 6 * 1.69 + 0.08, softMiddle = 11 * 1.69;
    CHECK (known.at (farStart, kFs, kTelDistanceGain) > 7.0);
    CHECK (live.at (farStart, kFs, kTelDistanceGain) < 2.0);
    CHECK (known.at (3.0, kFs, kTelDistanceGain) < 0.5);
    CHECK (known.at (softMiddle, kFs, kTelDistanceGain) < 2.0);
}

TEST_CASE ("Without a plan the timeline changes nothing", "[take][avda]")
{
    const auto in = song (kFs, { -14, -26, -18 });
    const auto p = settings (0.0, 3, 0.7);
    AvdaProcessor plain;
    plain.setParameters (p);
    plain.prepare (kFs, 512, 1);
    auto a = in;
    for (std::size_t i = 0; i + 512 <= a.size(); i += 512)
    {
        float* ch[1] = { a.data() + i };
        plain.process (ch, 1, 512);
    }
    auto b = play (p, in, kFs, nullptr, 777).out;
    a.resize (a.size() / 512 * 512);
    b.resize (a.size());
    CHECK (a == b);
}

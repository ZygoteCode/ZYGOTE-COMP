// Engine-level tests of the distance compensation (docs/DSP_MATHEMATICS.md section 12): the cues are fed
// directly, so each decision rule can be checked on its own. The audio-level behaviour is covered by
// SyllableDistanceTests.cpp.

#include "DSP/AVDA/DistanceCompensator.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <cmath>
#include <limits>

using namespace zygote::dsp;
using Catch::Matchers::WithinAbs;

namespace
{
constexpr double kRate = 1000.0;      // the engine is rate independent; 1 kHz keeps the tests fast
constexpr double kNoiseDb = -75.0;
constexpr double kCloseTilt = -20.0;  // 3-8 kHz level minus K-weighted level of a normal voice
constexpr int kVowelA = 17, kVowelI = 4;

struct Bench
{
    DistanceCompensator engine;
    DistanceCompensator::Config cfg;
    double phraseFloorDb = kNoiseDb;  // what the phrase memory reports

    Bench()
    {
        cfg.amount = 1.0;
        cfg.maxGainDb = 18.0;
        cfg.responseS = 0.5;
        cfg.guard = 0.75;
        engine.prepare (kRate);
    }

    /** A sustained vowel: level (dB), tilt (dB), vowel cell, pitch (Hz). */
    void sing (double seconds, double levelDb, double tiltDb = kCloseTilt, int cell = kVowelA, double f0Hz = 200.0)
    {
        DistanceCompensator::Inputs in {};
        in.active = true;
        in.voiced = 1.0;
        in.loudnessPower = dbToPower (levelDb);
        in.loudnessDb = in.vocalicDb = in.shortTermDb = levelDb;
        in.brightDb = levelDb + tiltDb;
        in.floorDb = phraseFloorDb;
        in.nucleus = true;
        in.vowelCell = cell;
        in.f0Hz = f0Hz;
        in.periodicity = 0.95;
        for (int i = 0; i < (int) (seconds * kRate); ++i)
            engine.process (in, cfg);
    }

    /** A pause: the room noise, without pitch. */
    void pause (double seconds)
    {
        DistanceCompensator::Inputs in {};
        in.loudnessPower = dbToPower (kNoiseDb);
        in.loudnessDb = in.vocalicDb = in.shortTermDb = kNoiseDb;
        in.brightDb = kNoiseDb - 6.0;
        in.floorDb = phraseFloorDb;
        in.vowelCell = -1;
        in.f0Hz = 200.0;
        in.periodicity = 0.1;
        for (int i = 0; i < (int) (seconds * kRate); ++i)
            engine.process (in, cfg);
    }

    /** Close reference: both vowels, with pauses that show the noise. */
    void close (int rounds = 4)
    {
        for (int r = 0; r < rounds; ++r)
        {
            sing (1.0, -20.0);
            pause (0.3);
            sing (1.0, -20.0, kCloseTilt + 6.0, kVowelI); // /i/ is brighter than /a/
            pause (0.3);
        }
    }
};
} // namespace

TEST_CASE ("Distance engine: a level drop with the same timbre is restored, a softer voice is not", "[distance][engine]")
{
    Bench far;
    far.close();
    far.sing (3.0, -30.0);
    CHECK (far.engine.gainDb() > 9.0);
    CHECK (far.engine.effort() < 0.05);
    CHECK_THAT (far.engine.levelReferenceDb(), WithinAbs (-20.0, 0.3));

    Bench soft;
    soft.close();
    soft.sing (3.0, -30.0, kCloseTilt - 7.0); // 0.7 dB darker per dB of level, as real singers
    CHECK (soft.engine.gainDb() < 0.5);

    // Sustained evidence makes the softer voice the new reference.
    soft.sing (12.0, -30.0, kCloseTilt - 7.0);
    CHECK_THAT (soft.engine.levelReferenceDb(), WithinAbs (-30.0, 1.0));
    CHECK (soft.engine.gainDb() < 0.5);
}

TEST_CASE ("Distance engine: one darker note does not move the close reference", "[distance][engine]")
{
    // Root cause of the 37 % recovery on long sung notes (v0.3.0): the fast evidence moved the
    // reference, which never came back.
    Bench b;
    b.close();
    b.sing (3.0, -32.0);
    REQUIRE (b.engine.gainDb() > 10.0);
    b.sing (1.5, -32.0, kCloseTilt - 8.0); // a darker note, still far
    CHECK_THAT (b.engine.levelReferenceDb(), WithinAbs (-20.0, 1.0));
    b.sing (3.0, -32.0);
    CHECK (b.engine.gainDb() > 9.5);
}

TEST_CASE ("Distance engine: the low, softer notes of a melody are not a distant voice", "[distance][engine][melody]")
{
    // The level follows the melody; the slope is learnt.
    const double slope = GENERATE (0.4, 0.8, 1.1);
    Bench b;
    auto note = [&] (double semitones, double extraDb = 0.0)
    {
        b.sing (0.6, -20.0 + slope * semitones + extraDb, kCloseTilt, kVowelA, 300.0 * std::pow (2.0, semitones / 12.0));
        b.pause (0.1);
    };
    for (int r = 0; r < 6; ++r)
        for (double st : { 0.0, 3.0, 5.0, 8.0, 5.0, 3.0, 0.0, -4.0 })
            note (st);
    INFO ("true slope " << slope << " dB/st, learnt " << b.engine.melodySlope());
    CHECK_THAT (b.engine.melodySlope(), WithinAbs (slope, 0.12));

    // A low phrase: softer by slope x interval, no gain.
    for (int i = 0; i < 6; ++i)
        note (-9.0);
    CHECK (b.engine.gainDb() < 1.0);

    // The same low phrase from farther away: restored.
    for (int i = 0; i < 8; ++i)
        note (-9.0, -10.0);
    CHECK (b.engine.gainDb() > 8.0);
}

TEST_CASE ("Distance engine: a vowel first heard in a softer passage keeps its effort evidence", "[distance][engine]")
{
    Bench b;
    for (int r = 0; r < 6; ++r)
    {
        b.sing (1.0, -20.0); // only /a/ near the microphone
        b.pause (0.3);
    }
    b.sing (3.0, -30.0, kCloseTilt - 7.0, kVowelI);
    CHECK (b.engine.effort() > 0.8);
    CHECK (b.engine.gainDb() < 0.5);
}

TEST_CASE ("Distance engine: legato singing without pauses does not switch the gain off", "[distance][engine][noise]")
{
    Bench b;
    b.close();
    // Eight seconds without a pause: the phrase floor climbs to the voice's own minimum.
    b.sing (4.0, -20.0);
    b.phraseFloorDb = -38.0;
    b.sing (6.0, -20.0);
    b.sing (4.0, -30.0);
    CHECK (b.engine.gainDb() > 9.0);

    // Real noise is not periodic: it keeps its margin (the lifted floor stays 25 dB below the voice).
    Bench noisy;
    noisy.phraseFloorDb = -48.0;
    DistanceCompensator::Inputs hiss {};
    hiss.loudnessPower = dbToPower (-48.0);
    hiss.loudnessDb = hiss.vocalicDb = hiss.shortTermDb = hiss.floorDb = -48.0;
    hiss.brightDb = -52.0;
    hiss.vowelCell = -1;
    hiss.periodicity = 0.1;
    for (int r = 0; r < 4; ++r)
    {
        noisy.sing (1.0, -20.0);
        for (int i = 0; i < 300; ++i)
            noisy.engine.process (hiss, noisy.cfg);
    }
    noisy.sing (4.0, -32.0);
    CHECK (noisy.engine.gainDb() <= 3.1); // -20 + 48 - 25
}

TEST_CASE ("Distance engine: a take that starts on the voice reads its timbre right at once", "[distance][engine][noise]")
{
    Bench b;
    b.sing (2.0, -20.0); // no pause yet: nothing to subtract
    CHECK_THAT (b.engine.tiltDb(), WithinAbs (kCloseTilt, 0.5));
    b.pause (0.5);
    b.sing (2.0, -20.0);
    CHECK_THAT (b.engine.tiltReferenceDb(), WithinAbs (kCloseTilt, 0.5));
}

TEST_CASE ("Distance engine: a reference saved before v0.3.1 learns the new tilt near the pinned level", "[distance][engine][state]")
{
    Bench b;
    b.engine.setPinnedReferences (-20.0, -20.0, std::numeric_limits<double>::quiet_NaN(), 0.0, 12.0);
    CHECK (std::isnan (b.engine.pinnedTiltDb()));
    b.close();
    CHECK (b.engine.levelReferenceDb() == -20.0);
    CHECK (std::isfinite (b.engine.tiltReferenceDb()));
    b.sing (3.0, -30.0, kCloseTilt - 7.0);
    CHECK (b.engine.effort() > 0.8); // the effort cue works again
    CHECK (b.engine.gainDb() < 0.5);

    REQUIRE (b.engine.learnReference());
    CHECK (std::isfinite (b.engine.pinnedTiltDb()));
}

TEST_CASE ("Distance engine: Effort Guard sets the protection of a softer voice", "[distance][engine]")
{
    double previous = 100.0;
    for (double guard : { 0.0, 0.25, 0.5, 0.75, 1.0 })
    {
        Bench b;
        b.cfg.guard = guard;
        b.close();
        b.sing (3.0, -30.0, kCloseTilt - 7.0);
        CHECK (b.engine.gainDb() <= previous + 1.0e-9);
        previous = b.engine.gainDb();
        if (guard == 0.0)
            CHECK (b.engine.gainDb() > 9.0);
        if (guard >= 0.75)
            CHECK (b.engine.gainDb() < 0.5);
    }
}

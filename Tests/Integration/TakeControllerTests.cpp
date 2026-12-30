// READ TAKE and smart loudness at plug-in level: a host with a timeline, the reading, the saved session, old sessions.
#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

namespace
{
namespace id = zygote::params::id;
using Phase = zygote::TakeController::Phase;

class FakeHost final : public juce::AudioPlayHead
{
public:
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo i;
        i.setIsPlaying (playing);
        if (hasTimeline)
            i.setTimeInSamples (sample);
        return i;
    }
    bool playing = false, hasTimeline = true;
    juce::int64 sample = 0;
};

/** Phrases of a vowel-like tone, loud and soft in turn, over a little noise. */
juce::AudioBuffer<float> makeSong (int channels, double seconds)
{
    juce::AudioBuffer<float> b (channels, (int) (seconds * 48000.0));
    juce::Random r (9);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / 48000.0, inPhrase = std::fmod (t, 1.6), syllable = std::fmod (inPhrase, 0.3);
        const bool soft = (int) (t / 1.6) % 3 == 1;
        double v = 0.0;
        if (inPhrase < 1.2 && syllable < 0.25)
            for (int k = 1; k <= 24; ++k)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * 150.0 * k * t) / k;
        v *= (soft ? 0.04 : 0.16) * juce::jmin (1.0, syllable / 0.02, juce::jmax (0.0, (0.25 - syllable) / 0.02));
        const float x = (float) v + 0.0002f * (r.nextFloat() * 2.0f - 1.0f);
        for (int c = 0; c < channels; ++c)
            b.setSample (c, i, x);
    }
    return b;
}

void set (zygote::ZygoteCompProcessor& p, const char* pid, float value)
{
    auto* param = p.getValueTreeState().getParameter (pid);
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

/** Plays the song from `from` samples on; polls like the plug-in's timer. Returns the share of blocks in which the take was in use. */
double playSong (zygote::ZygoteCompProcessor& p, FakeHost& host, const juce::AudioBuffer<float>& in, juce::AudioBuffer<float>* out = nullptr, int from = 0)
{
    auto copy = in;
    juce::MidiBuffer midi;
    host.playing = true;
    int used = 0, blocks = 0;
    for (int offset = from; offset + 480 <= in.getNumSamples(); offset += 480, ++blocks)
    {
        host.sample = offset;
        juce::AudioBuffer<float> view (copy.getArrayOfWritePointers(), copy.getNumChannels(), offset, 480);
        p.processBlock (view, midi);
        used += p.getMeters().takeInUse.load() ? 1 : 0;
        if (blocks % 10 == 9)
            p.getTakeController().poll();
    }
    host.playing = false;
    juce::AudioBuffer<float> rest (in.getNumChannels(), 480);
    for (int k = 0; k < 4; ++k)
    {
        rest.clear();
        p.processBlock (rest, midi);
        p.getTakeController().poll();
    }
    p.getTakeController().finish();
    if (out != nullptr)
        *out = copy;
    return (double) used / juce::jmax (1, blocks);
}

float gainAt (zygote::ZygoteCompProcessor& p, FakeHost& host, const juce::AudioBuffer<float>& in, double seconds)
{
    juce::AudioBuffer<float> part (in.getNumChannels(), 480);
    const int at = (int) (seconds * 48000.0) / 480 * 480;
    for (int c = 0; c < part.getNumChannels(); ++c)
        part.copyFrom (c, 0, in, c, at, 480);
    host.playing = true;
    host.sample = at;
    juce::MidiBuffer midi;
    p.processBlock (part, midi);
    host.playing = false;
    juce::AudioBuffer<float> rest (in.getNumChannels(), 480);
    rest.clear();
    p.processBlock (rest, midi);
    return p.getMeters().targetGainDb.load();
}
} // namespace

TEST_CASE ("READ TAKE: read once, then every playback has the gains, also from a saved session", "[plugin][take]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    FakeHost host;
    p.setPlayHead (&host);
    set (p, id::loudness, 1.0f);
    set (p, id::loudnessTarget, 3.0f);
    p.setPlayConfigDetails (2, 2, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& take = p.getTakeController();
    const auto song = makeSong (2, 12.0);

    CHECK (take.getPhase() == Phase::Empty);
    CHECK (playSong (p, host, song) == 0.0);
    CHECK (take.getPhase() == Phase::Empty); // nothing is read unasked

    take.startReading();
    CHECK (take.getPhase() == Phase::Armed);
    playSong (p, host, song);
    REQUIRE (take.getPhase() == Phase::Ready);
    CHECK_THAT (take.getSecondsRead(), Catch::Matchers::WithinAbs (12.0, 0.1));
    REQUIRE (take.getPlan() != nullptr);

    juce::AudioBuffer<float> first, second;
    CHECK (playSong (p, host, song, &first) > 0.99);
    CHECK (playSong (p, host, song, &second) > 0.99);

    // The switch takes it out of use and back.
    set (p, id::useTake, 0.0f);
    CHECK (playSong (p, host, song) == 0.0);
    set (p, id::useTake, 1.0f);

    // Another instance opens the session: the same gains at the same places.
    juce::MemoryBlock blob;
    p.getStateInformation (blob);
    zygote::ZygoteCompProcessor q;
    q.setPlayHead (&host);
    q.setStateInformation (blob.getData(), (int) blob.getSize());
    q.setPlayConfigDetails (2, 2, 48000.0, 480);
    q.prepareToPlay (48000.0, 480);
    q.getTakeController().poll();
    q.getTakeController().finish();
    REQUIRE (q.getTakeController().getPhase() == Phase::Ready);
    for (double s : { 0.2, 2.0, 5.0, 9.8 })
        CHECK_THAT (gainAt (q, host, song, s), Catch::Matchers::WithinAbs (gainAt (p, host, song, s), 0.15));

    // Saving the copy before anything has run keeps the take.
    zygote::ZygoteCompProcessor r;
    r.setStateInformation (blob.getData(), (int) blob.getSize());
    juce::MemoryBlock again;
    r.getStateInformation (again);
    const auto xml = juce::AudioProcessor::getXmlFromBinary (again.getData(), (int) again.getSize());
    REQUIRE (xml != nullptr);
    CHECK (xml->getChildByName ("Take") != nullptr);

    // A session without a take empties it.
    zygote::ZygoteCompProcessor fresh;
    juce::MemoryBlock none;
    fresh.getStateInformation (none);
    q.setStateInformation (none.getData(), (int) none.getSize());
    q.getTakeController().poll();
    CHECK (q.getTakeController().getPhase() == Phase::Empty);
    CHECK (playSong (q, host, song) == 0.0);
}

TEST_CASE ("READ TAKE: a changed setting gives new gains without reading again; CLEAR forgets", "[plugin][take]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    FakeHost host;
    p.setPlayHead (&host);
    set (p, id::loudnessTarget, 3.0f);
    p.setPlayConfigDetails (1, 1, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    auto& take = p.getTakeController();
    const auto song = makeSong (1, 8.0);
    take.startReading();
    playSong (p, host, song);
    REQUIRE (take.getPhase() == Phase::Ready);
    const float before = gainAt (p, host, song, 1.0);

    set (p, id::loudnessTarget, 1.0f); // -16 -> -23 LUFS
    for (int k = 0; k < 6; ++k)
        take.poll();
    take.finish();
    CHECK (take.getPhase() == Phase::Ready);
    CHECK_THAT (gainAt (p, host, song, 1.0), Catch::Matchers::WithinAbs (before - 7.0, 0.3));

    take.clear();
    CHECK (take.getPhase() == Phase::Empty);
    CHECK (take.getPlan() == nullptr);
    CHECK (playSong (p, host, song) == 0.0);
}

TEST_CASE ("READ TAKE needs a host that tells its timeline", "[plugin][take]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor p;
    FakeHost host;
    host.hasTimeline = false;
    p.setPlayHead (&host);
    p.setPlayConfigDetails (1, 1, 48000.0, 480);
    p.prepareToPlay (48000.0, 480);
    p.getTakeController().startReading();
    const auto song = makeSong (1, 2.0);
    juce::MidiBuffer midi;
    auto copy = song;
    host.playing = true;
    for (int offset = 0; offset + 480 <= copy.getNumSamples(); offset += 480)
    {
        juce::AudioBuffer<float> view (copy.getArrayOfWritePointers(), 1, offset, 480);
        p.processBlock (view, midi);
    }
    p.getTakeController().poll();
    CHECK (p.getTakeController().getPhase() == Phase::Armed);
    CHECK (p.getTakeController().isTimelineMissing());
    p.getTakeController().stopReading();
    CHECK (p.getTakeController().getPhase() == Phase::Empty);
}

TEST_CASE ("Smart loudness: off in sessions from before v0.5, and its gain is remembered", "[plugin][state][smart]")
{
    juce::ScopedJuceInitialiser_GUI juce;
    zygote::ZygoteCompProcessor a, b;
    juce::MemoryBlock blob;
    a.getStateInformation (blob);
    auto tree = juce::ValueTree::fromXml (*juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize()));
    tree.setProperty ("stateVersion", 4, nullptr);
    for (int i = tree.getNumChildren(); --i >= 0;)
        if (const auto pid = tree.getChild (i).getProperty ("id").toString(); pid == id::loudness || pid == id::noiseGuard || pid == id::useTake)
            tree.removeChild (i, nullptr);
    juce::MemoryBlock v4;
    juce::AudioProcessor::copyXmlToBinary (*tree.createXml(), v4);
    set (b, id::loudness, 0.9f);
    b.setStateInformation (v4.getData(), (int) v4.getSize());
    CHECK (b.readParameters().loudness == 0.0);

    // The gain found while playing is there again when the session is opened.
    FakeHost host;
    set (a, id::loudness, 1.0f);
    set (a, id::loudnessTarget, 3.0f);
    a.setPlayConfigDetails (1, 1, 48000.0, 480);
    a.prepareToPlay (48000.0, 480);
    a.setPlayHead (&host);
    const auto song = makeSong (1, 8.0);
    playSong (a, host, song);
    a.getStateInformation (blob);
    zygote::ZygoteCompProcessor c;
    c.setStateInformation (blob.getData(), (int) blob.getSize());
    c.setPlayConfigDetails (1, 1, 48000.0, 480);
    c.prepareToPlay (48000.0, 480);
    c.setPlayHead (&host);
    const float start = gainAt (c, host, song, 0.0);
    CHECK (std::abs (start) > 1.0f);
}

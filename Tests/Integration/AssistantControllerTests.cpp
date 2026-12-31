// The assistant at plug-in level: LISTEN while audio passes, the trials in the background, choosing, undoing, giving up.
#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

namespace
{
namespace id = zygote::params::id;
using Controller = zygote::AssistantController;
using Phase = Controller::Phase;

/** Phrases of a vowel-like tone, loud and soft in turn, over a little noise. */
juce::AudioBuffer<float> makeVoice (int channels, double seconds)
{
    juce::AudioBuffer<float> b (channels, (int) (seconds * 48000.0));
    juce::Random r (9);
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / 48000.0, inPhrase = std::fmod (t, 1.6), syllable = std::fmod (inPhrase, 0.3);
        const bool soft = (int) (t / 1.6) % 2 == 1;
        double v = 0.0;
        if (inPhrase < 1.4 && syllable < 0.25)
            for (int k = 1; k <= 24; ++k)
                v += std::sin (2.0 * juce::MathConstants<double>::pi * 150.0 * k * t) / k;
        v *= (soft ? 0.05 : 0.16) * juce::jmin (1.0, syllable / 0.02, juce::jmax (0.0, (0.25 - syllable) / 0.02));
        const float x = (float) v + 0.0002f * (r.nextFloat() * 2.0f - 1.0f);
        for (int c = 0; c < channels; ++c)
            b.setSample (c, i, x);
    }
    return b;
}

/** Feeds the audio and polls like the plug-in's timer; stops when the assistant has heard enough. */
void play (zygote::ZygoteCompProcessor& p, const juce::AudioBuffer<float>& in)
{
    auto copy = in;
    juce::MidiBuffer midi;
    for (int offset = 0, block = 0; offset + 480 <= in.getNumSamples(); offset += 480, ++block)
    {
        juce::AudioBuffer<float> view (copy.getArrayOfWritePointers(), copy.getNumChannels(), offset, 480);
        p.processBlock (view, midi);
        if (block % 10 == 9)
        {
            p.getAssistantController().poll();
            if (p.getAssistantController().getPhase() != Phase::Listening)
                return;
        }
    }
}

std::vector<float> values (zygote::ZygoteCompProcessor& p)
{
    std::vector<float> v;
    for (auto* x : p.getParameters())
        v.push_back (x->getValue());
    return v;
}

void set (zygote::ZygoteCompProcessor& p, const char* pid, float value)
{
    auto* param = p.getValueTreeState().getParameter (pid);
    REQUIRE (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}
} // namespace

TEST_CASE ("Background threads are waited for, however late they are", "[plugin][assistant][threads]")
{
    // Longer than the half second after which a juce::ThreadPool kills its threads.
    std::atomic<bool> finished { false };
    const auto begin = juce::Time::getMillisecondCounter();
    {
        zygote::BackgroundThread t (zygote::BackgroundThread::Priority::low, [&] {
            juce::Thread::sleep (900);
            finished.store (true);
        });
        REQUIRE_FALSE (t.waitFor (10));
    }
    REQUIRE (finished.load());
    REQUIRE (juce::Time::getMillisecondCounter() - begin >= 890);
}

TEST_CASE ("Assistant in the plug-in: listens, proposes, sets one choice as one undo step, brings back what was there", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    zygote::ZygoteCompProcessor p;
    p.setPlayConfigDetails (1, 1, 48000.0, 480);
    set (p, id::threshold, -28.0f);
    set (p, id::lookahead, 3.0f);
    p.prepareToPlay (48000.0, 480);
    p.getAutoController().setEnabled (true);
    auto& a = p.getAssistantController();
    REQUIRE (a.getPhase() == Phase::Idle);
    REQUIRE (a.getChosen() == Controller::kNone);

    a.listen();
    REQUIRE (a.getPhase() == Phase::Listening);
    REQUIRE (a.getProgress() == 0.0);
    play (p, makeVoice (1, 9.0));
    REQUIRE (a.getPhase() == Phase::Listening);
    a.stop(); // enough was heard
    REQUIRE (a.getPhase() == Phase::Trying);
    const auto before = values (p);
    a.finish();
    REQUIRE (a.getPhase() == Phase::Ready);
    REQUIRE (values (p) == before); // nothing changes by itself
    REQUIRE (a.getChosen() == Controller::kYours);
    REQUIRE (a.getResult().diagnosis().phraseRangeDb > 5.0);

    int choice = -1;
    for (int k = 0; k < zygote::dsp::Assistant::kNumKinds && choice < 0; ++k)
        if (a.getResult().proposals()[(size_t) k].valid)
            choice = k;
    REQUIRE (choice >= 0);
    const int steps = p.getEditHistory().getNumUndoSteps(), latency = p.getReportedLatency();
    a.apply (choice);
    REQUIRE (a.getChosen() == choice);
    REQUIRE_FALSE (p.getAutoController().isEnabled()); // it would go on moving what was chosen
    REQUIRE (p.getEditHistory().getNumUndoSteps() == steps + 1);
    REQUIRE (p.getReportedLatency() == latency);
    REQUIRE (p.getPresetManager().getCurrentName().startsWith ("Assistant: "));
    // The engine runs exactly what was measured.
    const auto want = a.getResult().proposals()[(size_t) choice].parameters;
    const auto got = p.readParameters();
    CHECK_THAT (got.thresholdDb, Catch::Matchers::WithinAbs (want.thresholdDb, 0.02));
    CHECK_THAT (got.ratio, Catch::Matchers::WithinAbs (want.ratio, 0.02));
    CHECK_THAT (got.kneeDb, Catch::Matchers::WithinAbs (want.kneeDb, 0.06));
    CHECK_THAT (got.attackMs, Catch::Matchers::WithinAbs (want.attackMs, 0.02));
    CHECK_THAT (got.releaseMs, Catch::Matchers::WithinAbs (want.releaseMs, 0.1));
    CHECK_THAT (got.peakCeilingDb, Catch::Matchers::WithinAbs (want.peakCeilingDb, 0.06));
    CHECK_THAT (got.amount, Catch::Matchers::WithinAbs (want.amount, 1e-3));
    CHECK_THAT (got.articulation, Catch::Matchers::WithinAbs (want.articulation, 1e-3));
    CHECK_THAT (got.sibilance, Catch::Matchers::WithinAbs (want.sibilance, 1e-3));
    CHECK_THAT (got.deEssDb, Catch::Matchers::WithinAbs (want.deEssDb, 0.06));
    CHECK_THAT (got.plosive, Catch::Matchers::WithinAbs (want.plosive, 1e-3));
    CHECK_THAT (got.plosiveCutDb, Catch::Matchers::WithinAbs (want.plosiveCutDb, 0.06));
    CHECK_THAT (got.phraseMemory, Catch::Matchers::WithinAbs (want.phraseMemory, 1e-3));
    CHECK_THAT (got.liftDb, Catch::Matchers::WithinAbs (want.liftDb, 0.06));
    CHECK_THAT (got.sidechainHpfHz, Catch::Matchers::WithinAbs (want.sidechainHpfHz, 1.0));
    CHECK_THAT (got.syllable, Catch::Matchers::WithinAbs (want.syllable, 1e-3));
    CHECK_THAT (got.syllableTarget, Catch::Matchers::WithinAbs (want.syllableTarget, 1e-3));
    CHECK_THAT (got.distance, Catch::Matchers::WithinAbs (want.distance, 1e-3));
    CHECK_THAT (got.breathDb, Catch::Matchers::WithinAbs (want.breathDb, 0.06));
    CHECK_THAT (got.loudness, Catch::Matchers::WithinAbs (want.loudness, 1e-3));
    CHECK_THAT (got.outputGainDb, Catch::Matchers::WithinAbs (want.outputGainDb, 0.02));
    CHECK (got.lookaheadMs == want.lookaheadMs);
    CHECK (got.truePeak == want.truePeak);
    CHECK (got.loudnessTarget == want.loudnessTarget);

    // One undo brings everything back; so does "Yours", as a step of its own.
    REQUIRE (p.getEditHistory().undo());
    REQUIRE (values (p) == before);
    REQUIRE (a.getChosen() == Controller::kYours);
    a.apply (choice);
    a.apply (Controller::kYours);
    REQUIRE (a.getChosen() == Controller::kYours);
    const auto back = values (p);
    for (size_t i = 0; i < back.size(); ++i)
        CHECK_THAT (back[i], Catch::Matchers::WithinAbs (before[i], 1e-5));
    set (p, id::ratio, 9.0f);
    REQUIRE (a.getChosen() == Controller::kNone);
}

TEST_CASE ("Assistant in the plug-in: listening does not change the sound; stopping early and giving up", "[plugin][assistant]")
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto voice = makeVoice (2, 8.0);
    zygote::ZygoteCompProcessor p, q;
    for (auto* x : { &p, &q })
    {
        x->setPlayConfigDetails (2, 2, 48000.0, 480);
        x->prepareToPlay (48000.0, 480);
    }
    p.getAssistantController().listen();
    auto a = voice, b = voice;
    juce::MidiBuffer midi;
    for (int offset = 0; offset + 480 <= voice.getNumSamples(); offset += 480)
        for (auto [x, buffer] : { std::pair { &p, &a }, std::pair { &q, &b } })
        {
            juce::AudioBuffer<float> view (buffer->getArrayOfWritePointers(), 2, offset, 480);
            x->processBlock (view, midi);
        }
    for (int c = 0; c < 2; ++c)
        REQUIRE (std::memcmp (a.getReadPointer (c), b.getReadPointer (c), sizeof (float) * (size_t) a.getNumSamples()) == 0);

    SECTION ("stopped with enough voice: goes on; cancelled: back to the start")
    {
        REQUIRE (p.getAssistantController().getSecondsKept() > Controller::kEnoughSeconds);
        p.getAssistantController().stop();
        REQUIRE (p.getAssistantController().getPhase() == Phase::Trying);
        p.getAssistantController().stop();
        REQUIRE (p.getAssistantController().getPhase() == Phase::Idle);
        // LISTEN again as soon as the cancelled run has ended.
        for (int i = 0; i < 2000 && p.getAssistantController().getPhase() != Phase::Listening; ++i)
        {
            p.getAssistantController().listen();
            juce::Thread::sleep (5);
        }
        REQUIRE (p.getAssistantController().getPhase() == Phase::Listening);
    }
    SECTION ("15 s of voice: goes on by itself")
    {
        q.getAssistantController().listen();
        play (q, makeVoice (2, 18.0));
        REQUIRE (q.getAssistantController().getPhase() == Phase::Trying);
        q.getAssistantController().stop();
    }
    SECTION ("stopped too early: says why")
    {
        q.getAssistantController().listen();
        juce::AudioBuffer<float> some (2, 48000);
        for (int c = 0; c < 2; ++c)
            some.copyFrom (c, 0, voice, c, 0, 48000);
        play (q, some);
        q.getAssistantController().stop();
        REQUIRE (q.getAssistantController().getPhase() == Phase::Idle);
        REQUIRE (q.getAssistantController().getMessage().isNotEmpty());
    }
    SECTION ("a minute without a voice: gives up")
    {
        q.getAssistantController().listen();
        juce::AudioBuffer<float> silence (2, 61 * 48000);
        silence.clear();
        play (q, silence);
        REQUIRE (q.getAssistantController().getPhase() == Phase::Idle);
        REQUIRE (q.getAssistantController().getMessage().contains ("No voice"));
    }
    // Leaving in the middle of a run must not hang: the destructors cancel it.
    if (p.getAssistantController().getPhase() == Phase::Listening && p.getAssistantController().getSecondsKept() > Controller::kEnoughSeconds)
        p.getAssistantController().stop();
}

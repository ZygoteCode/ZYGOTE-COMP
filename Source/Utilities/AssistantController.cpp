#include "Utilities/AssistantController.h"

#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

namespace zygote
{
namespace
{
    // A third of the logical processors, one to four: the host needs the rest.
    int numThreads() { return juce::jlimit (1, 4, juce::SystemStats::getNumCpus() / 3); }
} // namespace

AssistantController::AssistantController (ZygoteCompProcessor& p) : processor (p) {}

AssistantController::~AssistantController()
{
    cancel.store (true); // a trial looks at it every 10 ms of audio
}

void AssistantController::go (Phase next, const juce::String& why)
{
    phase = next;
    message = why;
    ++changes;
}

//==================================================================================================
void AssistantController::listen()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (phase == Phase::Listening || busy.load())
        return;
    const double rate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    captures.push_back (std::make_unique<dsp::VoiceCapture> (rate, juce::jmax (1, processor.getMainBusNumInputChannels()), dsp::Assistant::kListenSeconds));
    capture = captures.back().get();
    go (Phase::Listening);
    captureForAudio.store (capture);
}

void AssistantController::stop()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (phase == Phase::Listening)
    {
        captureForAudio.store (nullptr);
        if (capture->secondsKept() >= kEnoughSeconds)
            startTrying();
        else
            go (Phase::Idle, capture->secondsKept() > 0.0 ? "Stopped: a proposal needs at least 6 s of voice." : "");
    }
    else if (phase == Phase::Trying)
    {
        cancel.store (true);
        worker->hurry();
        go (Phase::Idle);
    }
}

void AssistantController::startTrying()
{
    // What "Yours" brings back.
    auto& state = processor.getValueTreeState();
    yours.clear();
    for (const auto& [id, value] : valuesOf ({}))
        yours.emplace_back (id, state.getParameter (id)->convertFrom0to1 (state.getParameter (id)->getValue()));
    yourName = processor.getPresetManager().getCurrentName();

    const float* audio[2] { capture->channel (0), capture->channel (capture->numChannels() - 1) };
    assistant->prepare (audio, capture->numChannels(), capture->written(), capture->sampleRate(), processor.readParameters());
    cancel.store (false);
    succeeded.store (false);
    busy.store (true);
    go (Phase::Trying);
    worker = std::make_unique<BackgroundThread> (BackgroundThread::Priority::low, [this] {
        // The trials are shared out among this thread and up to three more.
        const bool ok = assistant->run (
            [this] (int count, const std::function<void (int)>& body) {
                std::atomic<int> next { 0 };
                auto work = [&] {
                    for (int i; (i = next.fetch_add (1)) < count;)
                        body (i);
                };
                std::vector<std::unique_ptr<BackgroundThread>> others;
                for (int t = 1; t < juce::jmin (count, numThreads()); ++t)
                    others.push_back (std::make_unique<BackgroundThread> (BackgroundThread::Priority::low, work));
                work();
                for (auto& o : others)
                    while (! o->waitFor (20))
                        if (cancel.load())
                            o->hurry();
            },
            cancel);
        assistant->forgetAudio();
        succeeded.store (ok);
        busy.store (false, std::memory_order_release);
    });
}

void AssistantController::poll()
{
    if (phase == Phase::Listening)
    {
        const double kept = capture->secondsKept();
        const bool enough = kept >= kEnoughSeconds;
        if (capture->isFull() || (enough && capture->secondsOfSilence() > kEndedSeconds))
        {
            captureForAudio.store (nullptr);
            startTrying();
        }
        else if (processor.getSampleRate() > 0.0 && processor.getSampleRate() != capture->sampleRate())
        {
            captureForAudio.store (nullptr);
            go (Phase::Idle, "The sample rate changed: press LISTEN again.");
        }
        else if (! enough && capture->secondsHeard() > kGiveUpSeconds)
        {
            captureForAudio.store (nullptr);
            go (Phase::Idle, "No voice in the last minute: play a passage with singing or speech.");
        }
    }
    else if (phase == Phase::Trying && ! busy.load (std::memory_order_acquire))
    {
        go (succeeded.load() ? Phase::Ready : Phase::Idle);
    }

    // Recordings that are over and that the audio thread does not hold.
    const auto *current = captureForAudio.load(), *held = captureInAudio.load();
    captures.erase (std::remove_if (captures.begin(), captures.end(), [&] (const auto& c) { return c.get() != current && c.get() != held; }), captures.end());
    if (phase != Phase::Listening)
        capture = nullptr;
}

void AssistantController::finish()
{
    for (int i = 0; i < 60000 && phase == Phase::Trying; ++i)
    {
        if (busy.load (std::memory_order_acquire))
            juce::Thread::sleep (5);
        poll();
    }
}

double AssistantController::getProgress() const
{
    if (phase == Phase::Listening)
        return juce::jlimit (0.0, 1.0, capture->secondsKept() / dsp::Assistant::kListenSeconds);
    return phase == Phase::Trying ? assistant->progress() : phase == Phase::Ready ? 1.0 : 0.0;
}

//==================================================================================================
std::vector<std::pair<const char*, float>> AssistantController::valuesOf (const dsp::AvdaParameters& p)
{
    namespace id = params::id;
    return { { id::threshold, (float) p.thresholdDb },       { id::ratio, (float) p.ratio },
             { id::knee, (float) p.kneeDb },                 { id::attack, (float) p.attackMs },
             { id::release, (float) p.releaseMs },           { id::peakCeiling, (float) p.peakCeilingDb },
             { id::amount, (float) p.amount },               { id::articulation, (float) p.articulation },
             { id::sibilance, (float) p.sibilance },         { id::deEss, (float) p.deEssDb },
             { id::plosive, (float) p.plosive },             { id::plosiveCut, (float) p.plosiveCutDb },
             { id::phraseMemory, (float) p.phraseMemory },   { id::lift, (float) p.liftDb },
             { id::sidechainHpf, (float) p.sidechainHpfHz }, { id::syllable, (float) p.syllable },
             { id::syllableTarget, (float) p.syllableTarget }, { id::distance, (float) p.distance },
             { id::breath, (float) p.breathDb },             { id::loudness, (float) p.loudness },
             { id::mix, (float) p.mix },                     { id::outputGain, (float) p.outputGainDb } };
}

void AssistantController::apply (int choice)
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (phase != Phase::Ready)
        return;
    if (choice == kYours)
    {
        write (yours, yourName);
    }
    else
    {
        if (choice < 0 || choice >= dsp::Assistant::kNumKinds || ! assistant->proposals()[(std::size_t) choice].valid)
            return;
        // AUTO would go on moving what was just chosen.
        processor.getAutoController().setEnabled (false);
        write (valuesOf (assistant->proposals()[(std::size_t) choice].parameters), "Assistant: " + juce::String (dsp::Assistant::kindName (choice)));
    }
    ++changes;
}

int AssistantController::getChosen() const
{
    if (phase != Phase::Ready)
        return kNone;
    auto isSet = [this] (const std::vector<std::pair<const char*, float>>& values) {
        for (const auto& [id, value] : values)
            if (auto* p = processor.getValueTreeState().getParameter (id); std::abs (p->getValue() - p->convertTo0to1 (value)) > 1.0e-4f)
                return false;
        return true;
    };
    for (int kind = 0; kind < dsp::Assistant::kNumKinds; ++kind)
        if (const auto& p = assistant->proposals()[(std::size_t) kind]; p.valid && isSet (valuesOf (p.parameters)))
            return kind;
    return isSet (yours) ? kYours : kNone;
}

void AssistantController::write (const std::vector<std::pair<const char*, float>>& values, const juce::String& name)
{
    const EditHistory::ScopedAction edit (&processor.getEditHistory());
    for (const auto& [id, value] : values)
        if (auto* p = processor.getValueTreeState().getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    processor.getPresetManager().setCurrentName (name);
}

//==================================================================================================
void AssistantController::offer (const float* const* in, int numChannels, int numSamples) noexcept
{
    // Say which recording is held, then make sure it was still the present one: from there on poll() keeps it alive.
    auto* now = captureForAudio.load();
    for (dsp::VoiceCapture* seen = nullptr; ; now = seen)
    {
        captureInAudio.store (now);
        if ((seen = captureForAudio.load()) == now)
            break;
    }
    if (now != nullptr && numChannels > 0)
        now->offer (in, numChannels, numSamples);
}

void AssistantController::keep (bool voice, int numSamples) noexcept
{
    if (auto* held = captureInAudio.load (std::memory_order_relaxed)) // only this thread writes it
    {
        held->keep (voice, numSamples);
        captureInAudio.store (nullptr);
    }
}

} // namespace zygote

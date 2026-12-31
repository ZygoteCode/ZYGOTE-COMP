#include "Utilities/TakeController.h"

#include "DSP/Take/TakeArchive.h"
#include "Parameters/ParameterLayout.h"
#include "PluginProcessor/PluginProcessor.h"

namespace zygote
{
const juce::Identifier TakeController::kTakeType { "Take" };

namespace
{
    juce::MemoryBlock compress (const std::vector<std::uint8_t>& bytes)
    {
        juce::MemoryBlock out;
        if (bytes.empty())
            return out;
        juce::MemoryOutputStream stream (out, false);
        {
            juce::GZIPCompressorOutputStream gzip (stream, 6);
            gzip.write (bytes.data(), bytes.size());
        }
        stream.flush();
        return out;
    }

    juce::MemoryBlock expand (const juce::MemoryBlock& packed)
    {
        juce::MemoryBlock out;
        if (packed.getSize() == 0)
            return out;
        juce::MemoryInputStream in (packed, false);
        juce::GZIPDecompressorInputStream gzip (in);
        gzip.readIntoMemoryBlock (out);
        return out;
    }
} // namespace

TakeController::TakeController (ZygoteCompProcessor& p) : processor (p) {}

TakeController::~TakeController() = default;

//==================================================================================================
void TakeController::startReading()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (phase == Phase::Armed || phase == Phase::Reading)
        return;
    if (queue == nullptr)
        queue = std::make_unique<dsp::TakeQueue> (32768);
    for (dsp::TakeRow r; queue->pop (r);) {} // nothing of an earlier reading
    const double rate = processor.getSampleRate() > 0.0 ? processor.getSampleRate() : 48000.0;
    store.beginReading (settingsNow(), juce::roundToInt (0.010 * rate), rate);
    quietPolls = 0;
    phase = Phase::Armed;
    ++changes;
    queueForAudio.store (queue.get(), std::memory_order_release);
}

void TakeController::stopReading()
{
    JUCE_ASSERT_MESSAGE_THREAD
    if (phase != Phase::Armed && phase != Phase::Reading)
        return;
    queueForAudio.store (nullptr, std::memory_order_release);
    for (dsp::TakeRow r; queue != nullptr && queue->pop (r);)
        store.add (r);
    ++changes;
    if (store.isEmpty())
        phase = Phase::Empty;
    else
        solve (settingsNow());
}

void TakeController::clear()
{
    JUCE_ASSERT_MESSAGE_THREAD
    queueForAudio.store (nullptr, std::memory_order_release);
    if (queue != nullptr)
        for (dsp::TakeRow r; queue->pop (r);) {}
    store.clear();
    planForAudio.store (nullptr, std::memory_order_release);
    phase = Phase::Empty;
    ++changes;
    refreshArchive (true);
}

dsp::TakeSettings TakeController::settingsNow() const
{
    auto s = dsp::TakeSettings::from (processor.readParameters());
    processor.getPinnedDistanceReference (s.pinnedLevelDb, s.pinnedTiltDb, s.pinnedSemitones);
    return s;
}

void TakeController::solve (const dsp::TakeSettings& s)
{
    phase = Phase::Solving;
    solvedWith = lastSeen = s;
    settledPolls = 0;
    worker = nullptr; // one that is still at work on older rows is waited for,
    answer = nullptr; // and its answer is not wanted any more
    solving.store (true, std::memory_order_release);
    auto copy = std::make_shared<const dsp::TakeStore> (store);
    worker = std::make_unique<BackgroundThread> (BackgroundThread::Priority::normal, [this, copy, s] {
        auto plan = copy->solve (s);
        const juce::ScopedLock sl (answerLock);
        answer = std::move (plan);
        solving.store (false, std::memory_order_release);
    });
}

void TakeController::publish (std::unique_ptr<dsp::TakePlan> plan)
{
    plans.push_back (std::move (plan));
    planForAudio.store (plans.back().get(), std::memory_order_release);
    phase = Phase::Ready;
    ++changes;
}

void TakeController::poll()
{
    // A take that came with a session.
    juce::MemoryBlock restored;
    bool replace = false;
    {
        const juce::ScopedLock sl (archiveLock);
        std::swap (replace, restorePending);
        if (replace)
            restored = std::move (pendingArchive);
    }
    if (replace)
    {
        clear();
        const auto bytes = expand (restored);
        if (dsp::TakeArchive::read (static_cast<const std::uint8_t*> (bytes.getData()), bytes.getSize(), store))
        {
            const juce::ScopedLock sl (archiveLock);
            archive = restored;
            archivedChanges = store.changes();
        }
        if (! store.isEmpty())
            solve (settingsNow());
    }

    // Rows of the running reading.
    bool arrived = false;
    if (queue != nullptr && queueForAudio.load (std::memory_order_relaxed) != nullptr)
        for (dsp::TakeRow r; queue->pop (r);)
        {
            store.add (r);
            position = 0.01 * (double) r.inputTick;
            arrived = true;
        }
    if (arrived)
    {
        phase = Phase::Reading;
        quietPolls = 0;
        ++changes;
    }
    else if (phase == Phase::Reading && ! isPlaying() && ++quietPolls >= 3)
    {
        stopReading();
    }

    // A finished solution.
    std::unique_ptr<dsp::TakePlan> done;
    {
        const juce::ScopedLock sl (answerLock);
        done = std::move (answer);
    }
    if (done != nullptr && phase == Phase::Solving && ! solving.load (std::memory_order_acquire))
        publish (std::move (done));

    // A setting the gains depend on has moved, and rests again.
    if (phase == Phase::Ready)
    {
        const auto s = settingsNow();
        if (! (s == lastSeen))
        {
            lastSeen = s;
            settledPolls = 0;
        }
        else if (! (s == solvedWith) && ++settledPolls >= 2)
        {
            solve (s);
        }
    }

    // Older plans that the audio thread does not hold.
    const auto *current = planForAudio.load(), *held = planInAudio.load();
    plans.erase (std::remove_if (plans.begin(), plans.end(), [&] (const auto& p) { return p.get() != current && p.get() != held; }), plans.end());

    refreshArchive (false);
}

void TakeController::finish()
{
    for (int i = 0; i < 6000 && (solving.load (std::memory_order_acquire) || phase == Phase::Solving); ++i)
    {
        if (solving.load (std::memory_order_acquire))
            juce::Thread::sleep (2);
        else
            poll();
    }
}

//==================================================================================================
void TakeController::refreshArchive (bool force)
{
    if (! force && (phase == Phase::Armed || phase == Phase::Reading || store.changes() == archivedChanges))
        return;
    auto packed = compress (dsp::TakeArchive::write (store));
    const juce::ScopedLock sl (archiveLock);
    archive = std::move (packed);
    archivedChanges = store.changes();
}

juce::ValueTree TakeController::save() const
{
    const juce::ScopedLock sl (archiveLock);
    const auto& bytes = restorePending ? pendingArchive : archive;
    if (bytes.getSize() == 0)
        return {};
    juce::ValueTree t (kTakeType);
    t.setProperty ("data", bytes.toBase64Encoding(), nullptr);
    return t;
}

void TakeController::restore (const juce::ValueTree& tree)
{
    juce::MemoryBlock bytes;
    if (tree.isValid())
        bytes.fromBase64Encoding (tree.getProperty ("data").toString());
    const juce::ScopedLock sl (archiveLock);
    pendingArchive = std::move (bytes);
    restorePending = true;
}

//==================================================================================================
void TakeController::beginBlock (dsp::AvdaProcessor& engine, juce::AudioPlayHead* playHead, bool useTake) noexcept
{
    bool runs = false, placed = false;
    std::int64_t sample = 0;
    if (playHead != nullptr)
        if (const auto info = playHead->getPosition())
        {
            runs = info->getIsPlaying();
            if (const auto t = info->getTimeInSamples())
            {
                sample = *t;
                placed = true;
            }
        }
    playing.store (runs, std::memory_order_relaxed);
    timelineMissing.store (runs && ! placed, std::memory_order_relaxed);
    const double rate = processor.getSampleRate();
    playheadSeconds.store (placed && rate > 0.0 ? (double) sample / rate : -1.0, std::memory_order_relaxed);

    engine.setTransport (runs && placed, sample);
    engine.setTakeQueue (queueForAudio.load (std::memory_order_acquire));
    // Say which plan is held, then make sure it was still the current one: from there on poll() keeps it alive.
    const auto* plan = planForAudio.load();
    for (const dsp::TakePlan* seen = nullptr; ; plan = seen)
    {
        planInAudio.store (plan);
        if ((seen = planForAudio.load()) == plan)
            break;
    }
    engine.setTakePlan (useTake ? plan : nullptr);
}

} // namespace zygote

#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <thread>

namespace zygote
{
/** A thread that runs one function and is always waited for.

    juce::ThreadPool ends its threads by force when they have not stopped half a second after being asked to, and a thread
    killed by force leaves the locks it held behind: whoever closes the plug-in may then wait for ever. On a busy computer
    a thread of low priority can easily be late by half a second. This one is never killed; whoever waits for it gives it
    normal priority first. */
class BackgroundThread
{
public:
    enum class Priority
    {
        low, // below everything that has to be on time
        normal
    };

    BackgroundThread (Priority priority, std::function<void()> toRun);
    /** Waits for the function to end, however long it takes. */
    ~BackgroundThread();

    /** Somebody is waiting for it: from low to normal priority. Any thread. */
    void hurry() noexcept { setPriority (Priority::normal); }
    /** False when the function has not ended after that time. */
    [[nodiscard]] bool waitFor (int milliseconds) const { return finished.wait (milliseconds); }

private:
    void setPriority (Priority p) noexcept;

    std::function<void()> function;
    juce::WaitableEvent finished { true };
    std::thread thread;

    JUCE_DECLARE_NON_COPYABLE (BackgroundThread)
};

} // namespace zygote

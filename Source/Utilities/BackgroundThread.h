#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <system_error>
#include <thread>

namespace zygote
{
/** A thread that runs one function and is always waited for.

    juce::ThreadPool ends its threads by force when they have not stopped half a second after being asked to, and a thread
    killed by force leaves the locks it held behind: whoever closes the plug-in may then wait for ever. This one is never
    killed.

    It has normal priority on purpose. On Windows a low one can get no time at all for tens of seconds while other programs
    keep every core busy, and somebody is waiting for the answer. The audio threads of the host stand far above. */
class BackgroundThread
{
public:
    explicit BackgroundThread (std::function<void()> toRun) : function (std::move (toRun))
    {
        try
        {
            thread = std::thread ([this] { function(); });
        }
        catch (const std::system_error&) // the system has no thread to give: here and now, then
        {
            function();
        }
    }
    /** Waits for the function to end, however long it takes. */
    ~BackgroundThread()
    {
        if (thread.joinable())
            thread.join();
    }

private:
    std::function<void()> function;
    std::thread thread;

    JUCE_DECLARE_NON_COPYABLE (BackgroundThread)
};

} // namespace zygote

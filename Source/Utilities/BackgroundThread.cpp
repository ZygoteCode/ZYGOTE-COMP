#include "Utilities/BackgroundThread.h"

#include <system_error>

#if JUCE_WINDOWS
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

namespace zygote
{
BackgroundThread::BackgroundThread (Priority priority, std::function<void()> toRun) : function (std::move (toRun))
{
    auto all = [this] {
        function();
        finished.signal();
    };
    try
    {
        thread = std::thread (all);
    }
    catch (const std::system_error&) // the system has no thread to give: here and now, then
    {
        all();
    }
    if (priority != Priority::normal)
        setPriority (priority);
}

BackgroundThread::~BackgroundThread()
{
    hurry();
    if (thread.joinable())
        thread.join();
}

void BackgroundThread::setPriority (Priority p) noexcept
{
   #if JUCE_WINDOWS
    if (thread.joinable())
        ::SetThreadPriority (thread.native_handle(), p == Priority::low ? THREAD_PRIORITY_LOWEST : THREAD_PRIORITY_NORMAL);
   #else
    juce::ignoreUnused (p); // elsewhere the system's default
   #endif
}

} // namespace zygote

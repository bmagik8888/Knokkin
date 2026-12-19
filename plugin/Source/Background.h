#pragma once
// Work that reads folders (MIDI kits, YOUR SOUNDS) runs on a thread nobody waits for on the host's screen thread
// (round 63: FL Studio froze while KNOKKIN waited for a folder read to finish). On Windows the thread keeps the
// plug-in's DLL loaded until it ends, so FL Studio can close KNOKKIN while a slow read is still finishing.
#include <thread>
#include <atomic>
#include <chrono>
#include <utility>

namespace knokk
{
void* pinModule();             // Background.cpp: one more hold on this DLL (nothing on other systems)
void unpinAndExit (void* h);   // let go of it and end the thread (returns at once on other systems)

/// Run `fn` on a thread of its own; nobody joins it.
template <typename F> void startDetached (F fn)
{
    void* h = pinModule();
    std::thread ([h, f = std::move (fn)]() mutable
    {
        { auto job = std::move (f); job(); }   // what it holds is let go before the DLL may be
        unpinAndExit (h);
    }).detach();
}

/// Wait up to `ms` for `busy` to fall (asked to stop first); true when it did.
inline bool waitIdle (const std::atomic<bool>& busy, int ms)
{
    for (int i = 0; i < ms / 5 && busy.load(); ++i) std::this_thread::sleep_for (std::chrono::milliseconds (5));
    return ! busy.load();
}
} // namespace knokk

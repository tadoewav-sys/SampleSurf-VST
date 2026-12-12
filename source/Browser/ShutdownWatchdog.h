#pragma once

#include <windows.h>

namespace samplesurf
{
// Lives only in the helper process. The host never waits for Chromium.
class ShutdownWatchdog
{
public:
    ~ShutdownWatchdog()
    {
        if (finished != nullptr)
            SetEvent(finished);
        if (worker != nullptr)
        {
            WaitForSingleObject(worker, INFINITE);
            CloseHandle(worker);
        }
        if (finished != nullptr)
            CloseHandle(finished);
        if (owner != nullptr)
            CloseHandle(owner);
    }

    bool start(DWORD ownerId, HANDLE stopEvent)
    {
        owner = OpenProcess(SYNCHRONIZE, FALSE, ownerId);
        finished = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (owner == nullptr || finished == nullptr)
            return false;

        stop = stopEvent;
        worker = CreateThread(nullptr, 0, watch, this, 0, nullptr);
        return worker != nullptr;
    }

private:
    static DWORD WINAPI watch(void* context)
    {
        const auto& self = *static_cast<ShutdownWatchdog*>(context);
        HANDLE handles[] { self.finished, self.stop, self.owner };
        const auto result = WaitForMultipleObjects(3, handles, FALSE, INFINITE);
        if (result != WAIT_OBJECT_0 && WaitForSingleObject(self.finished, 5000) == WAIT_TIMEOUT)
            TerminateProcess(GetCurrentProcess(), 8);
        return 0;
    }

    HANDLE owner = nullptr;
    HANDLE finished = nullptr;
    HANDLE stop = nullptr;
    HANDLE worker = nullptr;
};
}

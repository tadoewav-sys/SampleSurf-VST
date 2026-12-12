#include "Browser/BrowserProcess.h"

#include <cstddef>
#include <string>
#include <vector>

namespace samplesurf
{
BrowserProcess::~BrowserProcess()
{
    reset();
}

bool BrowserProcess::start(const std::filesystem::path& executable, HWND parent, BrowserTestMode test)
{
    if (isRunning() || !IsWindow(parent))
        return false;
    reset();

    SECURITY_ATTRIBUTES inherited { sizeof(inherited), nullptr, TRUE };
    ready = CreateEventW(&inherited, TRUE, FALSE, nullptr);
    stop = CreateEventW(&inherited, TRUE, FALSE, nullptr);
    audioMapping = SharedBrowserAudio::create();
    if (ready == nullptr || stop == nullptr || !audioMapping)
    {
        reset();
        return false;
    }

    SIZE_T bytes = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &bytes);
    if (bytes == 0)
    {
        reset();
        return false;
    }

    std::vector<std::byte> storage(bytes);
    STARTUPINFOEXW startup {};
    startup.StartupInfo.cb = sizeof(startup);
    startup.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
    if (!InitializeProcThreadAttributeList(startup.lpAttributeList, 1, 0, &bytes))
    {
        reset();
        return false;
    }

    HANDLE handles[] { ready, stop, audioMapping->handle() };
    const auto attributeSet = UpdateProcThreadAttribute(startup.lpAttributeList, 0,
        PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), nullptr, nullptr);
    PROCESS_INFORMATION launched {};
    BOOL success = FALSE;
    if (attributeSet)
    {
        auto command = L"\"" + executable.wstring() + L"\" --samplesurf-parent="
            + std::to_wstring(reinterpret_cast<UINT_PTR>(parent))
            + L" --samplesurf-owner=" + std::to_wstring(GetCurrentProcessId())
            + L" --samplesurf-ready=" + std::to_wstring(reinterpret_cast<UINT_PTR>(ready))
            + L" --samplesurf-stop=" + std::to_wstring(reinterpret_cast<UINT_PTR>(stop))
            + L" --samplesurf-audio=" + std::to_wstring(reinterpret_cast<UINT_PTR>(audioMapping->handle()));
        if (test == BrowserTestMode::navigation)
            command += L" --samplesurf-smoke-test";
        else if (test == BrowserTestMode::audio)
            command += L" --samplesurf-audio-test";

        success = CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, TRUE,
                                 EXTENDED_STARTUPINFO_PRESENT, nullptr, executable.parent_path().c_str(),
                                 &startup.StartupInfo, &launched);
    }
    DeleteProcThreadAttributeList(startup.lpAttributeList);

    if (!success)
    {
        reset();
        return false;
    }

    CloseHandle(launched.hThread);
    SetHandleInformation(ready, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(stop, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(audioMapping->handle(), HANDLE_FLAG_INHERIT, 0);
    process = launched.hProcess;
    return true;
}

void BrowserProcess::requestStop() noexcept
{
    if (stop != nullptr)
        SetEvent(stop);
}

bool BrowserProcess::isReady() const noexcept
{
    return ready != nullptr && WaitForSingleObject(ready, 0) == WAIT_OBJECT_0;
}

bool BrowserProcess::isRunning() const noexcept
{
    return process != nullptr && WaitForSingleObject(process, 0) == WAIT_TIMEOUT;
}

DWORD BrowserProcess::exitCode() const noexcept
{
    DWORD result = 0;
    if (process != nullptr)
        GetExitCodeProcess(process, &result);
    return result;
}

void BrowserProcess::reset() noexcept
{
    requestStop();
    for (auto* handle : { process, ready, stop })
        if (handle != nullptr)
            CloseHandle(handle);
    process = ready = stop = nullptr;
    audioMapping.reset();
}
}

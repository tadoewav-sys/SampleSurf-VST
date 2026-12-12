#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <filesystem>

namespace samplesurf
{
class BrowserProcess
{
public:
    BrowserProcess() = default;
    ~BrowserProcess();

    BrowserProcess(const BrowserProcess&) = delete;
    BrowserProcess& operator=(const BrowserProcess&) = delete;

    bool start(const std::filesystem::path& executable, HWND parent, bool smokeTest = false);
    void requestStop() noexcept;
    bool isReady() const noexcept;
    bool isRunning() const noexcept;
    DWORD exitCode() const noexcept;

private:
    void reset() noexcept;

    HANDLE process = nullptr;
    HANDLE ready = nullptr;
    HANDLE stop = nullptr;
};
}

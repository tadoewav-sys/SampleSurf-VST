#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <filesystem>
#include "SharedBrowserAudio.h"

namespace samplesurf
{
enum class BrowserTestMode { none, navigation, audio };

class BrowserProcess
{
public:
    // CEF_RESULT_CODE_NORMAL_EXIT_AUTO_DE_ELEVATED
    static constexpr DWORD autoDeElevatedExitCode = 38;

    BrowserProcess() = default;
    ~BrowserProcess();

    BrowserProcess(const BrowserProcess&) = delete;
    BrowserProcess& operator=(const BrowserProcess&) = delete;

    bool start(const std::filesystem::path& executable, HWND parent, BrowserTestMode test = BrowserTestMode::none);
    void requestStop() noexcept;
    bool isReady() const noexcept;
    bool isRunning() const noexcept;
    DWORD exitCode() const noexcept;
    std::shared_ptr<SharedBrowserAudio> audio() const { return audioMapping; }

private:
    void reset() noexcept;

    std::shared_ptr<SharedBrowserAudio> audioMapping;
    HANDLE process = nullptr;
    HANDLE ready = nullptr;
    HANDLE stop = nullptr;
};
}

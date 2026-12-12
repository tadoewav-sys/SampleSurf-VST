#include "Browser/BrowserProcess.h"

#include <chrono>
#include <filesystem>
#include <iostream>

namespace
{
using namespace std::chrono_literals;

template<typename Predicate>
bool waitFor(Predicate completed, std::chrono::seconds timeout = 20s)
{
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    do
    {
        MSG message {};
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (completed())
            return true;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    }
    while (std::chrono::steady_clock::now() < deadline);
    return false;
}

HWND createHost(int x)
{
    return CreateWindowExW(0, L"STATIC", L"SampleSurf embedded browser test",
        WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE, x, 50, 600, 400,
        nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
}

bool check(bool passed, const char* description)
{
    if (!passed)
        std::cerr << description << '\n';
    return passed;
}
}

int wmain(int argc, wchar_t* argv[])
{
    if (argc != 2 || !std::filesystem::is_regular_file(argv[1]))
        return 1;

    const auto a = createHost(20);
    const auto b = createHost(650);
    if (!check(a && b, "Could not create the two host windows"))
        return 1;

    samplesurf::BrowserProcess first, second;
    if (!check(first.start(argv[1], a, samplesurf::BrowserTestMode::navigation) && second.start(argv[1], b, samplesurf::BrowserTestMode::navigation), "Could not launch both helpers"))
        return 1;
    if (!check(waitFor([&] { return (first.isReady() && second.isReady())
                                     || !first.isRunning() || !second.isRunning(); })
               && first.isReady() && second.isReady() && first.isRunning() && second.isRunning(),
               "The embedded helpers did not independently render the fixture"))
    {
        std::cerr << "Helper exit codes: " << first.exitCode() << ", " << second.exitCode() << '\n';
        if (first.exitCode() == samplesurf::BrowserProcess::autoDeElevatedExitCode
            || second.exitCode() == samplesurf::BrowserProcess::autoDeElevatedExitCode)
            std::cerr << "Run CTest in a PowerShell window opened without Run as administrator.\n";
        return 1;
    }

    const auto pane = FindWindowExW(a, nullptr, L"SampleSurfBrowserPane", nullptr);
    if (!check(pane && FindWindowExW(b, nullptr, L"SampleSurfBrowserPane", nullptr),
               "Browser windows must be children of their own hosts"))
        return 1;

    SetWindowPos(a, nullptr, 0, 0, 760, 500, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    if (!check(waitFor([&]
        {
            RECT parent {}, child {};
            return GetClientRect(a, &parent) && GetClientRect(pane, &child)
                && parent.right == child.right && parent.bottom == child.bottom;
        }, 5s), "The native browser pane did not follow a host resize"))
        return 1;

    first.requestStop();
    if (!check(waitFor([&] { return !first.isRunning(); }, 10s) && first.exitCode() == 0 && second.isRunning(),
               "Closing the first helper must leave the second one running"))
        return 1;
    DestroyWindow(a);

    const auto reopened = createHost(20);
    if (!check(reopened && first.start(argv[1], reopened, samplesurf::BrowserTestMode::navigation)
               && waitFor([&] { return first.isReady() || !first.isRunning(); }) && first.isReady(),
               "Reopening a browser must create a new helper"))
        return 1;

    // Exercise editor teardown while the helper still owns a native child.
    first.requestStop();
    DestroyWindow(reopened);
    second.requestStop();
    DestroyWindow(b);
    if (!check(waitFor([&] { return !first.isRunning() && !second.isRunning(); }, 10s)
               && first.exitCode() == 0 && second.exitCode() == 0,
               "Both helpers must shut down after editor teardown"))
        return 1;
}

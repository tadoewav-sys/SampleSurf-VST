#include <windows.h>
#include <objbase.h>

#include "EmbeddedWindow.h"
#include "ShutdownWatchdog.h"
#include "SharedBrowserAudio.h"
#if SAMPLESURF_BROWSER_TEST_FIXTURE
#include "BrowserFixture.h"
#include "include/base/cef_bind.h"
#include "include/base/cef_callback.h"
#include "include/wrapper/cef_closure_task.h"
#endif

#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_parser.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_string_visitor.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"

#include <atomic>
#include <charconv>
#include <string_view>
#include <filesystem>
#include <iterator>
#include <limits>
#include <memory>
#include <system_error>

namespace
{
constexpr auto firstPage = "data:text/plain,SampleSurf-first";
constexpr auto secondPage = "data:text/plain,SampleSurf-second";
constexpr auto navigationFailed = 4;
constexpr auto rendererExited = 5;
constexpr auto smokeIncomplete = 6;

std::string audioFixtureUrl(bool test)
{
#if SAMPLESURF_BROWSER_TEST_FIXTURE
    if (test)
    {
        const std::string_view html(browserFixtureHtml);
        return "data:text/html;base64," + CefBase64Encode(html.data(), html.size()).ToString();
    }
#else
    (void) test;
#endif
    return {};
}

class SmokePageVisitor final : public CefStringVisitor
{
public:
    SmokePageVisitor(CefRefPtr<CefBrowser> browser, int& result, HANDLE readyEvent)
        : target(browser), exitCode(result), ready(readyEvent) {}

private:
    void Visit(const CefString& content) override
    {
        exitCode = content.ToString().find("SampleSurf-second") != std::string::npos ? 0 : navigationFailed;
        if (ready != nullptr && exitCode == 0)
            SetEvent(ready);
        else
            target->GetHost()->CloseBrowser(true);
    }

    CefRefPtr<CefBrowser> target;
    int& exitCode;
    HANDLE ready;
    IMPLEMENT_REFCOUNTING(SmokePageVisitor);
};

class BrowserClient final : public CefClient,
                            public CefLifeSpanHandler,
                            public CefDisplayHandler,
                            public CefAudioHandler,
                            public CefLoadHandler,
                            public CefRequestHandler,
                            public CefPermissionHandler,
                            public CefDownloadHandler
{
public:
    BrowserClient(bool smokeTest, int& result, samplesurf::EmbeddedWindow* embeddedWindow, HANDLE readyEvent,
                  std::shared_ptr<samplesurf::SharedBrowserAudio> mapping = {}, std::string fixtureUrl = {})
        : smoke(smokeTest), exitCode(result), embedded(embeddedWindow), ready(readyEvent),
          audio(std::move(mapping)), fixture(std::move(fixtureUrl)) {}

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    CefRefPtr<CefDisplayHandler> GetDisplayHandler() override { return this; }
    CefRefPtr<CefAudioHandler> GetAudioHandler() override
    {
        return audio ? CefRefPtr<CefAudioHandler>(this) : nullptr;
    }

    bool GetAudioParameters(CefRefPtr<CefBrowser>, CefAudioParameters& parameters) override
    {
        parameters.channel_layout = CEF_CHANNEL_LAYOUT_STEREO;
        parameters.sample_rate = samplesurf::SharedBrowserAudio::sampleRate;
        parameters.frames_per_buffer = 480;
        return true;
    }

    void OnAudioStreamStarted(CefRefPtr<CefBrowser>, const CefAudioParameters& parameters, int count) override
    {
        const bool supported = parameters.sample_rate == static_cast<int>(samplesurf::SharedBrowserAudio::sampleRate)
                            && (count == 1 || count == 2);
        channels.store(supported ? count : 0, std::memory_order_relaxed);
        audio->setState(supported ? samplesurf::BrowserAudioState::streaming : samplesurf::BrowserAudioState::failed);
    }

    void OnAudioStreamPacket(CefRefPtr<CefBrowser>, const float** data, int frames, int64_t) override
    {
        const auto count = channels.load(std::memory_order_relaxed);
        if (count && data && data[0] && (count == 1 || data[1]) && frames > 0)
            audio->write(data[0], data[count - 1], static_cast<std::size_t>(frames));
    }

    void OnAudioStreamStopped(CefRefPtr<CefBrowser>) override
    {
        channels.store(0, std::memory_order_relaxed);
        if (audio->state() != samplesurf::BrowserAudioState::failed)
            audio->setState(samplesurf::BrowserAudioState::idle);
    }

    void OnAudioStreamError(CefRefPtr<CefBrowser>, const CefString&) override
    {
        channels.store(0, std::memory_order_relaxed);
        audio->setState(samplesurf::BrowserAudioState::failed);
    }

    void OnAddressChange(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame> frame, const CefString& url) override
    {
        if (embedded && frame->IsMain())
            embedded->updateAddress(url);
    }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return this; }
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

    bool OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest> request,
                        bool, bool) override
    {
        auto url = request->GetURL();
        if (url == "about:blank" || (smoke && (url == firstPage || url == secondPage))
            || (!fixture.empty() && url == fixture))
            return false;

        CefURLParts parts;
        if (!CefParseURL(url, parts))
            return true;

        const CefString scheme(&parts.scheme);
        return scheme != "https" && scheme != "http";
    }

    bool OnBeforePopup(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, int, const CefString&,
                       const CefString&, CefLifeSpanHandler::WindowOpenDisposition, bool, const CefPopupFeatures&,
                       CefWindowInfo&, CefRefPtr<CefClient>&, CefBrowserSettings&,
                       CefRefPtr<CefDictionaryValue>&, bool*) override
    {
        return true;
    }

    bool CanDownload(CefRefPtr<CefBrowser>, const CefString&, const CefString&) override
    {
        return false;
    }

    bool OnBeforeDownload(CefRefPtr<CefBrowser>, CefRefPtr<CefDownloadItem>, const CefString&,
                          CefRefPtr<CefBeforeDownloadCallback>) override
    {
        return true;
    }

    bool OnRequestMediaAccessPermission(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, const CefString&,
                                        uint32_t, CefRefPtr<CefMediaAccessCallback> callback) override
    {
        callback->Cancel();
        return true;
    }

    bool OnShowPermissionPrompt(CefRefPtr<CefBrowser>, uint64_t, const CefString&, uint32_t,
                                CefRefPtr<CefPermissionPromptCallback> callback) override
    {
        callback->Continue(CEF_PERMISSION_RESULT_DENY);
        return true;
    }

    void OnLoadEnd(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, int status) override
    {
        if (!frame->IsMain() || status >= 400)
            return;

        const auto url = frame->GetURL();
#if SAMPLESURF_BROWSER_TEST_FIXTURE
        if (!fixture.empty() && url == fixture && !fixtureStarted)
        {
            fixtureStarted = true;
            CefPostDelayedTask(TID_UI, base::BindOnce([](CefRefPtr<CefBrowser> source)
            {
                auto host = source->GetHost();
                host->SetFocus(true);
                CefMouseEvent click;
                click.x = 32;
                click.y = 20;
                host->SendMouseClickEvent(click, MBT_LEFT, false, 1);
                host->SendMouseClickEvent(click, MBT_LEFT, true, 1);
            }, browser), 500);
        }
#endif
        if (!smoke)
            return;
        if (!visitedFirst && url == firstPage)
        {
            visitedFirst = true;
            frame->LoadURL(secondPage);
        }
        else if (visitedFirst && url == secondPage)
        {
            frame->GetText(new SmokePageVisitor(browser, exitCode, ready));
        }
    }

    void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode error,
                     const CefString&, const CefString&) override
    {
        if ((smoke || !fixture.empty()) && frame->IsMain() && error != ERR_ABORTED)
        {
            exitCode = navigationFailed;
            browser->GetHost()->CloseBrowser(true);
        }
    }

    void OnRenderProcessTerminated(CefRefPtr<CefBrowser> browser, TerminationStatus, int,
                                   const CefString&) override
    {
        exitCode = rendererExited;
        browser->GetHost()->CloseBrowser(true);
    }

    void OnBeforeClose(CefRefPtr<CefBrowser>) override
    {
        if (embedded)
            embedded->detachBrowser();
        CefQuitMessageLoop();
    }

private:
    const bool smoke;
    int& exitCode;
    samplesurf::EmbeddedWindow* embedded;
    HANDLE ready;
    std::shared_ptr<samplesurf::SharedBrowserAudio> audio;
    const std::string fixture;
    std::atomic<int> channels { 0 };
#if SAMPLESURF_BROWSER_TEST_FIXTURE
    bool fixtureStarted = false;
#endif
    bool visitedFirst = false;
    IMPLEMENT_REFCOUNTING(BrowserClient);
};

class BrowserViewDelegate final : public CefBrowserViewDelegate
{
    ChromeToolbarType GetChromeToolbarType(CefRefPtr<CefBrowserView>) override
    {
        return CEF_CTT_NORMAL;
    }

    IMPLEMENT_REFCOUNTING(BrowserViewDelegate);
};

class BrowserWindow final : public CefWindowDelegate
{
public:
    explicit BrowserWindow(CefRefPtr<CefBrowserView> view) : browserView(view) {}

private:
    void OnWindowCreated(CefRefPtr<CefWindow> window) override
    {
        window->SetTitle("SampleSurf Browser");
        CefBoxLayoutSettings layoutSettings;
        layoutSettings.horizontal = false;
        auto layout = window->SetToBoxLayout(layoutSettings);
        window->AddChildView(browserView);
        if (auto toolbar = browserView->GetChromeToolbar())
            window->AddChildViewAt(toolbar, 0);
        layout->SetFlexForView(browserView, 1);
        window->Show();
        browserView->RequestFocus();
    }

    bool CanClose(CefRefPtr<CefWindow>) override
    {
        const auto browser = browserView->GetBrowser();
        return !browser || browser->GetHost()->TryCloseBrowser();
    }

    CefSize GetPreferredSize(CefRefPtr<CefView>) override { return { 1100, 720 }; }

    CefRefPtr<CefBrowserView> browserView;
    IMPLEMENT_REFCOUNTING(BrowserWindow);
};

class BrowserApp final : public CefApp, public CefBrowserProcessHandler
{
public:
    BrowserApp(bool smokeTest, bool testAudio, int& result, samplesurf::EmbeddedSession session,
               std::shared_ptr<samplesurf::SharedBrowserAudio> mapping)
        : smoke(smokeTest), audioTest(testAudio), exitCode(result), embedding(session), audio(std::move(mapping)) {}

    void disposeWindow() { embedded.reset(); }

    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }

private:
    void OnContextInitialized() override
    {
        const auto fixture = audioFixtureUrl(audioTest);
        const CefString url(fixture.empty() ? (smoke ? firstPage : "about:blank") : fixture);
        if (embedding.parent != nullptr)
        {
            embedded = std::make_unique<samplesurf::EmbeddedWindow>(embedding);
            CefRefPtr<BrowserClient> client(new BrowserClient(smoke, exitCode, embedded.get(), embedding.ready, audio, fixture));
            if (!embedded->open(client, url))
            {
                exitCode = navigationFailed;
                CefQuitMessageLoop();
            }
            else if (!smoke)
            {
                SetEvent(embedding.ready);
            }
            return;
        }

        CefBrowserSettings settings;
        CefRefPtr<BrowserClient> client(new BrowserClient(smoke, exitCode, nullptr, nullptr));
        auto view = CefBrowserView::CreateBrowserView(client, url,
                                                      settings, nullptr, nullptr, new BrowserViewDelegate());
        if (!view || !CefWindow::CreateTopLevelWindow(new BrowserWindow(view)))
        {
            exitCode = navigationFailed;
            CefQuitMessageLoop();
        }
    }

    const bool smoke, audioTest;
    int& exitCode;
    samplesurf::EmbeddedSession embedding;
    std::shared_ptr<samplesurf::SharedBrowserAudio> audio;
    std::unique_ptr<samplesurf::EmbeddedWindow> embedded;
    IMPLEMENT_REFCOUNTING(BrowserApp);
};

UINT_PTR readSwitch(CefCommandLine& commandLine, const char* name)
{
    const auto value = commandLine.GetSwitchValue(name).ToString();
    UINT_PTR number = 0;
    const auto result = std::from_chars(value.data(), value.data() + value.size(), number);
    return result.ec == std::errc{} && result.ptr == value.data() + value.size() ? number : 0;
}

bool readEmbeddedSession(CefCommandLine& commandLine, samplesurf::EmbeddedSession& session)
{
    if (!commandLine.HasSwitch("samplesurf-parent"))
        return true;

    const auto owner = readSwitch(commandLine, "samplesurf-owner");
    session = { reinterpret_cast<HWND>(readSwitch(commandLine, "samplesurf-parent")),
                static_cast<DWORD>(owner),
                reinterpret_cast<HANDLE>(readSwitch(commandLine, "samplesurf-ready")),
                reinterpret_cast<HANDLE>(readSwitch(commandLine, "samplesurf-stop")) };
    if (owner == 0 || owner > std::numeric_limits<DWORD>::max() || !session.parentIsValid()
        || !session.ready || !session.stop || session.ready == session.stop)
        return false;

    // The host passes these two events only to the helper. Renderers cannot inherit them.
    return SetHandleInformation(session.ready, HANDLE_FLAG_INHERIT, 0)
        && SetHandleInformation(session.stop, HANDLE_FLAG_INHERIT, 0);
}

// CEF coordinates browser instances using root_cache_path, even when the
// profile's cache is in memory. Each helper gets its own temporary root.
std::filesystem::path createSessionDirectory()
{
    GUID session {};
    wchar_t guid[40] {};
    if (FAILED(CoCreateGuid(&session)) || StringFromGUID2(session, guid, static_cast<int>(std::size(guid))) == 0)
        return {};

    std::error_code error;
    const auto temporary = std::filesystem::temp_directory_path(error);
    if (error)
        return {};

    auto directory = temporary / (std::wstring(L"SampleSurf-Browser-") + guid);
    if (!std::filesystem::create_directory(directory, error))
        return {};

    return directory;
}
}

int RunWinMain(HINSTANCE instance, LPWSTR, int, void* sandbox, cef_version_info_t*)
{
    if (sandbox == nullptr)
        return 2;

    const CefMainArgs args(instance);
    const int subprocessResult = CefExecuteProcess(args, nullptr, sandbox);
    if (subprocessResult >= 0)
        return subprocessResult;

    auto commandLine = CefCommandLine::CreateCommandLine();
    commandLine->InitFromString(::GetCommandLineW());
    const bool smoke = commandLine->HasSwitch("samplesurf-smoke-test");
    const bool audioTest = commandLine->HasSwitch("samplesurf-audio-test");
    samplesurf::EmbeddedSession embedding;
    if (!readEmbeddedSession(*commandLine, embedding))
        return 7;
    std::shared_ptr<samplesurf::SharedBrowserAudio> audio;
    if (embedding.parent != nullptr)
    {
        audio = samplesurf::SharedBrowserAudio::attach(
            reinterpret_cast<HANDLE>(readSwitch(*commandLine, "samplesurf-audio")));
        if (!audio)
            return 7;
    }
#if !SAMPLESURF_BROWSER_TEST_FIXTURE
    if (audioTest)
        return 7;
#endif
    commandLine = nullptr;
    samplesurf::ShutdownWatchdog watchdog;
    if (embedding.parent != nullptr && !watchdog.start(embedding.owner, embedding.stop))
        return 7;

    const auto session = createSessionDirectory();
    if (session.empty())
        return 3;

    CefSettings settings;
    settings.command_line_args_disabled = true;
    CefString(&settings.root_cache_path) = session.wstring();
    CefString(&settings.log_file) = (session / L"cef.log").wstring();
    int result = smoke ? smokeIncomplete : 0;
    CefRefPtr<BrowserApp> app(new BrowserApp(smoke, audioTest, result, embedding, std::move(audio)));
    if (CefInitialize(args, settings, app, sandbox))
    {
        CefRunMessageLoop();
        app->disposeWindow();
        CefShutdown();
    }
    else
    {
        const int cefError = CefGetExitCode();
        result = cefError != 0 ? cefError : navigationFailed;
    }

    std::error_code cleanupError;
    std::filesystem::remove_all(session, cleanupError);
    return result;
}

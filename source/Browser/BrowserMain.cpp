#include <windows.h>
#include <objbase.h>

#include "include/cef_app.h"
#include "include/cef_client.h"
#include "include/cef_parser.h"
#include "include/cef_sandbox_win.h"
#include "include/cef_string_visitor.h"
#include "include/views/cef_box_layout.h"
#include "include/views/cef_browser_view.h"
#include "include/views/cef_window.h"

#include <filesystem>
#include <iterator>
#include <system_error>

namespace
{
constexpr auto firstPage = "data:text/plain,SampleSurf-first";
constexpr auto secondPage = "data:text/plain,SampleSurf-second";
constexpr auto navigationFailed = 4;
constexpr auto rendererExited = 5;
constexpr auto smokeIncomplete = 6;

class SmokePageVisitor final : public CefStringVisitor
{
public:
    SmokePageVisitor(CefRefPtr<CefBrowser> browser, int& result) : target(browser), exitCode(result) {}

private:
    void Visit(const CefString& content) override
    {
        exitCode = content.ToString().find("SampleSurf-second") != std::string::npos ? 0 : navigationFailed;
        target->GetHost()->CloseBrowser(true);
    }

    CefRefPtr<CefBrowser> target;
    int& exitCode;
    IMPLEMENT_REFCOUNTING(SmokePageVisitor);
};

class BrowserClient final : public CefClient,
                            public CefLifeSpanHandler,
                            public CefLoadHandler,
                            public CefRequestHandler,
                            public CefPermissionHandler,
                            public CefDownloadHandler
{
public:
    BrowserClient(bool smokeTest, int& result) : smoke(smokeTest), exitCode(result) {}

    CefRefPtr<CefLifeSpanHandler> GetLifeSpanHandler() override { return this; }
    CefRefPtr<CefLoadHandler> GetLoadHandler() override { return this; }
    CefRefPtr<CefRequestHandler> GetRequestHandler() override { return this; }
    CefRefPtr<CefPermissionHandler> GetPermissionHandler() override { return this; }
    CefRefPtr<CefDownloadHandler> GetDownloadHandler() override { return this; }

    bool OnBeforeBrowse(CefRefPtr<CefBrowser>, CefRefPtr<CefFrame>, CefRefPtr<CefRequest> request,
                        bool, bool) override
    {
        auto url = request->GetURL();
        if (url == "about:blank" || (smoke && (url == firstPage || url == secondPage)))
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
        if (!smoke || !frame->IsMain() || status >= 400)
            return;

        const auto url = frame->GetURL();
        if (!visitedFirst && url == firstPage)
        {
            visitedFirst = true;
            frame->LoadURL(secondPage);
        }
        else if (visitedFirst && url == secondPage)
        {
            frame->GetText(new SmokePageVisitor(browser, exitCode));
        }
    }

    void OnLoadError(CefRefPtr<CefBrowser> browser, CefRefPtr<CefFrame> frame, ErrorCode error,
                     const CefString&, const CefString&) override
    {
        if (smoke && frame->IsMain() && error != ERR_ABORTED)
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

    void OnBeforeClose(CefRefPtr<CefBrowser>) override { CefQuitMessageLoop(); }

private:
    const bool smoke;
    int& exitCode;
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
    BrowserApp(bool smokeTest, int& result) : smoke(smokeTest), exitCode(result) {}

    CefRefPtr<CefBrowserProcessHandler> GetBrowserProcessHandler() override { return this; }

private:
    void OnContextInitialized() override
    {
        CefBrowserSettings settings;
        CefRefPtr<BrowserClient> client(new BrowserClient(smoke, exitCode));
        auto view = CefBrowserView::CreateBrowserView(client, smoke ? firstPage : "about:blank",
                                                      settings, nullptr, nullptr, new BrowserViewDelegate());
        if (!view || !CefWindow::CreateTopLevelWindow(new BrowserWindow(view)))
        {
            exitCode = navigationFailed;
            CefQuitMessageLoop();
        }
    }

    const bool smoke;
    int& exitCode;
    IMPLEMENT_REFCOUNTING(BrowserApp);
};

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
    commandLine = nullptr;

    const auto session = createSessionDirectory();
    if (session.empty())
        return 3;

    CefSettings settings;
    settings.command_line_args_disabled = true;
    CefString(&settings.root_cache_path) = session.wstring();
    CefString(&settings.log_file) = (session / L"cef.log").wstring();
    int result = smoke ? smokeIncomplete : 0;
    CefRefPtr<BrowserApp> app(new BrowserApp(smoke, result));
    if (CefInitialize(args, settings, app, sandbox))
    {
        CefRunMessageLoop();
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

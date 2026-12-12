#include <windows.h>
#include <commctrl.h>

#include "EmbeddedWindow.h"
#include <algorithm>
#include <string>

namespace samplesurf
{
namespace
{
constexpr auto windowClass = L"SampleSurfBrowserPane";
constexpr auto toolbarHeight = 36;
constexpr auto timer = 1;
constexpr auto backId = 101;
constexpr auto forwardId = 102;
constexpr auto reloadId = 103;
constexpr auto goId = 104;

CefRect contentBounds(const RECT& area)
{
    return { 0, toolbarHeight, static_cast<int>(std::max(1L, area.right)),
             static_cast<int>(std::max(1L, area.bottom - toolbarHeight)) };
}
}

bool EmbeddedSession::parentIsValid() const noexcept
{
    DWORD actualOwner = 0;
    return GetWindowThreadProcessId(parent, &actualOwner) != 0 && actualOwner == owner;
}

EmbeddedWindow::~EmbeddedWindow()
{
    if (IsWindow(window))
        DestroyWindow(window);
}

bool EmbeddedWindow::open(CefRefPtr<CefClient> client, const CefString& initialUrl)
{
    if (!session.parentIsValid())
        return false;

    const auto instance = GetModuleHandleW(nullptr);
    WNDCLASSW definition {};
    definition.lpfnWndProc = windowProcedure;
    definition.hInstance = instance;
    definition.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    definition.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    definition.lpszClassName = windowClass;
    if (RegisterClassW(&definition) == 0 && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        return false;

    RECT area {};
    if (!GetClientRect(session.parent, &area))
        return false;

    window = CreateWindowExW(WS_EX_NOPARENTNOTIFY, windowClass, L"SampleSurf Browser",
        WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
        0, 0, area.right, area.bottom, session.parent, nullptr, instance, this);
    if (window == nullptr)
        return false;

    const auto addButton = [this, instance](const wchar_t* text, int id)
    {
        return CreateWindowExW(WS_EX_NOPARENTNOTIFY, L"BUTTON", text, WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            0, 0, 0, 0, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
    };
    back = addButton(L"Back", backId);
    forward = addButton(L"Forward", forwardId);
    reload = addButton(L"Reload", reloadId);
    go = addButton(L"Go", goId);
    address = CreateWindowExW(WS_EX_CLIENTEDGE | WS_EX_NOPARENTNOTIFY, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 0, 0, 0, 0, window, nullptr, instance, nullptr);
    if (!back || !forward || !reload || !go || !address
        || !SetWindowSubclass(address, addressProcedure, 1, reinterpret_cast<DWORD_PTR>(this)))
        return false;

    SendMessageW(address, EM_SETLIMITTEXT, 4096, 0);
    for (auto control : { back, forward, reload, go, address })
        SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetStockObject(DEFAULT_GUI_FONT)), FALSE);

    if (SetTimer(window, timer, 50, nullptr) == 0)
        return false;
    layout();
    CefWindowInfo windowInfo;
    windowInfo.SetAsChild(window, contentBounds(area));
    windowInfo.runtime_style = CEF_RUNTIME_STYLE_ALLOY;
    browser = CefBrowserHost::CreateBrowserSync(windowInfo, client, initialUrl, CefBrowserSettings(), nullptr, nullptr);
    return browser != nullptr;
}

void EmbeddedWindow::layout()
{
    RECT area {};
    if (!GetClientRect(window, &area))
        return;

    MoveWindow(back, 6, 6, 54, 24, TRUE);
    MoveWindow(forward, 64, 6, 64, 24, TRUE);
    MoveWindow(reload, 132, 6, 60, 24, TRUE);
    MoveWindow(address, 198, 6, std::max(1L, area.right - 250), 24, TRUE);
    MoveWindow(go, std::max(198L, area.right - 47), 6, 41, 24, TRUE);
    if (browser)
    {
        const auto bounds = contentBounds(area);
        MoveWindow(browser->GetHost()->GetWindowHandle(), bounds.x, bounds.y, bounds.width, bounds.height, TRUE);
    }
}

void EmbeddedWindow::tick()
{
    RECT target {}, current {};
    if (WaitForSingleObject(session.stop, 0) != WAIT_TIMEOUT || !session.parentIsValid()
        || !GetClientRect(session.parent, &target))
    {
        requestClose();
        return;
    }
    if (GetClientRect(window, &current) && (current.right != target.right || current.bottom != target.bottom))
        SetWindowPos(window, nullptr, 0, 0, target.right, target.bottom, SWP_NOZORDER | SWP_NOACTIVATE);
}

void EmbeddedWindow::requestClose()
{
    if (closing)
        return;
    closing = true;
    if (browser)
        browser->GetHost()->CloseBrowser(true);
}

void EmbeddedWindow::detachBrowser()
{
    browser = nullptr;
}

void EmbeddedWindow::updateAddress(const CefString& url)
{
    if (address && GetFocus() != address)
        SetWindowTextW(address, url.ToWString().c_str());
}

void EmbeddedWindow::navigate()
{
    if (!browser || closing)
        return;
    std::wstring text(static_cast<std::size_t>(GetWindowTextLengthW(address)) + 1, L'\0');
    text.resize(static_cast<std::size_t>(GetWindowTextW(address, text.data(), static_cast<int>(text.size()))));
    const auto start = text.find_first_not_of(L" \t");
    if (start == std::wstring::npos)
        return;
    text = text.substr(start, text.find_last_not_of(L" \t") - start + 1);
    if (text.find(L"://") == std::wstring::npos)
        text = L"https://" + text;
    if (auto frame = browser->GetMainFrame())
    {
        frame->LoadURL(text);
        browser->GetHost()->SetFocus(true);
    }
}

LRESULT CALLBACK EmbeddedWindow::addressProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam,
                                                  UINT_PTR, DWORD_PTR data)
{
    auto& self = *reinterpret_cast<EmbeddedWindow*>(data);
    if (message == WM_KEYDOWN && wParam == VK_RETURN)
    {
        self.navigate();
        return 0;
    }
    if (message == WM_CHAR && wParam == VK_RETURN)
        return 0;
    return DefSubclassProc(hwnd, message, wParam, lParam);
}

LRESULT CALLBACK EmbeddedWindow::windowProcedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_NCCREATE)
    {
        const auto* create = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
    }
    auto* self = reinterpret_cast<EmbeddedWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self == nullptr)
        return DefWindowProcW(hwnd, message, wParam, lParam);

    switch (message)
    {
        case WM_SIZE:
            if (self->address)
                self->layout();
            return 0;
        case WM_TIMER:
            self->tick();
            return 0;
        case WM_COMMAND:
            if (self->browser)
            {
                switch (LOWORD(wParam))
                {
                    case backId: self->browser->GoBack(); break;
                    case forwardId: self->browser->GoForward(); break;
                    case reloadId: self->browser->Reload(); break;
                    case goId: self->navigate(); break;
                }
            }
            return 0;
        case WM_CLOSE:
            self->requestClose();
            return 0;
        case WM_DESTROY:
            KillTimer(hwnd, timer);
            self->requestClose();
            return 0;
        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}
}

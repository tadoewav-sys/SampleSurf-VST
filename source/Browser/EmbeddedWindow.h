#pragma once

#include "include/cef_browser.h"
#include "include/cef_client.h"

namespace samplesurf
{
struct EmbeddedSession
{
    HWND parent = nullptr;
    DWORD owner = 0;
    HANDLE ready = nullptr;
    HANDLE stop = nullptr;

    bool parentIsValid() const noexcept;
};

class EmbeddedWindow
{
public:
    explicit EmbeddedWindow(EmbeddedSession session) : session(session) {}
    ~EmbeddedWindow();

    bool open(CefRefPtr<CefClient>, const CefString& initialUrl);
    void updateAddress(const CefString&);
    void detachBrowser();

private:
    static LRESULT CALLBACK windowProcedure(HWND, UINT, WPARAM, LPARAM);
    static LRESULT CALLBACK addressProcedure(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);
    void layout();
    void tick();
    void requestClose();
    void navigate();

    EmbeddedSession session;
    CefRefPtr<CefBrowser> browser;
    HWND window = nullptr;
    HWND address = nullptr;
    HWND back = nullptr;
    HWND forward = nullptr;
    HWND reload = nullptr;
    HWND go = nullptr;
    bool closing = false;
};
}

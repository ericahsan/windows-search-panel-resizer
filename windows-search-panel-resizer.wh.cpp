// ==WindhawkMod==
// @id              windows-search-panel-resizer
// @name            Windows Search Panel Resizer
// @description     Set the left/right panel proportions in Windows 11 Search
// @version         1.0
// @author          Zerrow
// @github          https://github.com/ericahsan
// @license         GPL-3.0
// @include         SearchHost.exe
// @architecture    x86-64
// @compilerOptions -lole32 -loleaut32 -lruntimeobject
// ==/WindhawkMod==

// GPL-3.0. The WebView2 interface and RunFromWindowThread are copied from
// m417z's Windows 11 Start Menu Styler and Start Menu Size mods.

// ==WindhawkModSettings==
/*
- leftPercent: 55
  $name: Left panel width (%)
  $description: 0 to 100. The right panel gets the rest.
*/
// ==/WindhawkModSettings==

#include <windhawk_utils.h>

#include <inspectable.h>

#include <algorithm>
#include <atomic>
#include <string>

#undef GetCurrentTime

#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.UI.Xaml.h>
#include <winrt/Windows.UI.Xaml.Media.h>

namespace wux = winrt::Windows::UI::Xaml;

constexpr winrt::guid IID_WebView2Standalone_IWebView2{
    0x59C47E46,
    0xCC96,
    0x525F,
    {0xA1, 0x7C, 0x2C, 0x21, 0x3F, 0x98, 0x84, 0x47}};

struct WebView2Standalone_IWebView2 : ::IInspectable {
    virtual int32_t __stdcall get_CoreWebView2(void**) noexcept = 0;
    virtual int32_t __stdcall get_CoreWebView2Controller(void**) noexcept = 0;
    virtual int32_t __stdcall EnsureCoreWebView2Async(void**) noexcept = 0;
    virtual int32_t __stdcall ExecuteScriptAsync(void*, void**) noexcept = 0;
    virtual int32_t __stdcall get_Source(void**) noexcept = 0;
    virtual int32_t __stdcall put_Source(void*) noexcept = 0;
    virtual int32_t __stdcall get_CanGoForward(bool*) noexcept = 0;
    virtual int32_t __stdcall put_CanGoForward(bool) noexcept = 0;
    virtual int32_t __stdcall get_CanGoBack(bool*) noexcept = 0;
    virtual int32_t __stdcall put_CanGoBack(bool) noexcept = 0;
    virtual int32_t __stdcall Reload() noexcept = 0;
    virtual int32_t __stdcall GoForward() noexcept = 0;
    virtual int32_t __stdcall GoBack() noexcept = 0;
    virtual int32_t __stdcall NavigateToString(void*) noexcept = 0;
    virtual int32_t __stdcall Close() noexcept = 0;
    virtual int32_t __stdcall add_NavigationCompleted(void*, winrt::event_token*) noexcept = 0;
    virtual int32_t __stdcall remove_NavigationCompleted(winrt::event_token) noexcept = 0;
    virtual int32_t __stdcall add_WebMessageReceived(void*, winrt::event_token*) noexcept = 0;
    virtual int32_t __stdcall remove_WebMessageReceived(winrt::event_token) noexcept = 0;
    virtual int32_t __stdcall add_NavigationStarting(void*, winrt::event_token*) noexcept = 0;
    virtual int32_t __stdcall remove_NavigationStarting(winrt::event_token) noexcept = 0;
    virtual int32_t __stdcall add_CoreProcessFailed(void*, winrt::event_token*) noexcept = 0;
    virtual int32_t __stdcall remove_CoreProcessFailed(winrt::event_token) noexcept = 0;
    virtual int32_t __stdcall add_CoreWebView2Initialized(void*, winrt::event_token*) noexcept = 0;
    virtual int32_t __stdcall remove_CoreWebView2Initialized(winrt::event_token) noexcept = 0;
};

using RunFromWindowThreadProc_t = void(WINAPI*)(PVOID parameter);

bool RunFromWindowThread(HWND hWnd,
                         RunFromWindowThreadProc_t proc,
                         PVOID procParam) {
    static const UINT runFromWindowThreadRegisteredMsg =
        RegisterWindowMessage(L"Windhawk_RunFromWindowThread_" WH_MOD_ID);

    struct RUN_FROM_WINDOW_THREAD_PARAM {
        RunFromWindowThreadProc_t proc;
        PVOID procParam;
    };

    DWORD dwThreadId = GetWindowThreadProcessId(hWnd, nullptr);
    if (dwThreadId == 0) {
        return false;
    }

    if (dwThreadId == GetCurrentThreadId()) {
        proc(procParam);
        return true;
    }

    HHOOK hook = SetWindowsHookEx(
        WH_CALLWNDPROC,
        [](int nCode, WPARAM wParam, LPARAM lParam) -> LRESULT {
            if (nCode == HC_ACTION) {
                const CWPSTRUCT* cwp = (const CWPSTRUCT*)lParam;
                if (cwp->message == runFromWindowThreadRegisteredMsg) {
                    RUN_FROM_WINDOW_THREAD_PARAM* param =
                        (RUN_FROM_WINDOW_THREAD_PARAM*)cwp->lParam;
                    param->proc(param->procParam);
                }
            }

            return CallNextHookEx(nullptr, nCode, wParam, lParam);
        },
        nullptr, dwThreadId);
    if (!hook) {
        return false;
    }

    RUN_FROM_WINDOW_THREAD_PARAM param;
    param.proc = proc;
    param.procParam = procParam;
    SendMessage(hWnd, runFromWindowThreadRegisteredMsg, 0, (LPARAM)&param);

    UnhookWindowsHookEx(hook);

    return true;
}

std::atomic<int> g_left{55};
std::atomic<bool> g_restore{false};
HANDLE g_stopEvent;
HANDLE g_thread;

std::wstring BuildScript() {
    if (g_restore) {
        return L"document.getElementById('wh-search-split')?.remove();";
    }

    int left = g_left;
    int right = 100 - left;
    const std::wstring l =
        L"#horizontalScrollBar:has(> #qfPreviewPane) > #qfContainer";
    const std::wstring r =
        L"#horizontalScrollBar > #qfPreviewPane";
    const std::wstring reset =
        L"min-width:0!important;max-width:none!important;"
        L"width:auto!important;overflow-x:hidden!important;";

    auto rule = [&](const std::wstring& selector, int share) {
        if (share == 0) {
            return selector + L"{display:none!important}";
        }
        return selector + L"{flex:" + std::to_wstring(share) +
               L" 1 0px!important;" + reset + L"}";
    };

    std::wstring css = rule(l, left) + rule(r, right) +
                       L"#qfPreviewPane #localPane,"
                       L"#qfPreviewPane #localScrollArea,"
                       L"#qfPreviewPane .previewDataSection,"
                       L"#qfPreviewPane .previewIcon"
                       L"{max-width:100%!important;min-width:0!important;"
                       L"box-sizing:border-box!important}";

    return L"(()=>{let s=document.getElementById('wh-search-split');"
           L"if(!s){s=document.createElement('style');"
           L"s.id='wh-search-split';document.head.appendChild(s);}"
           L"const c='" +
           css + L"';if(s.textContent!==c)s.textContent=c;})();";
}

void RunInWebViews(wux::DependencyObject const& element,
                   winrt::hstring const& script) {
    if (winrt::get_class_name(element) ==
        L"WebView2Standalone.Controls.WebView2") {
        winrt::com_ptr<WebView2Standalone_IWebView2> webView;
        if (SUCCEEDED(((IUnknown*)winrt::get_abi(element))
                          ->QueryInterface(IID_WebView2Standalone_IWebView2,
                                           webView.put_void()))) {
            void* operation = nullptr;
            HRESULT hr = webView->ExecuteScriptAsync(
                *(void**)(&script), &operation);
            if (operation) {
                ((IUnknown*)operation)->Release();
            }
            if (FAILED(hr)) {
                Wh_Log(L"ExecuteScriptAsync: %08X", hr);
            }
        }
        return;
    }

    int count = wux::Media::VisualTreeHelper::GetChildrenCount(element);
    for (int i = 0; i < count; i++) {
        RunInWebViews(wux::Media::VisualTreeHelper::GetChild(element, i),
                      script);
    }
}

void ApplyOnUiThread(PVOID) {
    try {
        auto window = wux::Window::Current();
        if (!window || !window.Content()) {
            return;
        }
        RunInWebViews(window.Content(), winrt::hstring(BuildScript()));
    } catch (...) {
        Wh_Log(L"Error %08X", winrt::to_hresult().value);
    }
}

void Apply() {
    EnumWindows(
        [](HWND hWnd, LPARAM) -> BOOL {
            DWORD pid = 0;
            WCHAR name[64];
            if (GetWindowThreadProcessId(hWnd, &pid) &&
                pid == GetCurrentProcessId() &&
                GetClassName(hWnd, name, ARRAYSIZE(name)) &&
                _wcsicmp(name, L"Windows.UI.Core.CoreWindow") == 0) {
                RunFromWindowThread(hWnd, ApplyOnUiThread, nullptr);
            }
            return TRUE;
        },
        0);
}

// Reapplies once a second, so a recreated search page is picked up. The script
// changes nothing when the style is already in place.
DWORD WINAPI Worker(LPVOID) {
    do {
        Apply();
    } while (WaitForSingleObject(g_stopEvent, 1000) == WAIT_TIMEOUT);
    return 0;
}

void LoadSettings() {
    g_left = std::clamp(Wh_GetIntSetting(L"leftPercent"), 0, 100);
}

BOOL Wh_ModInit() {
    LoadSettings();
    g_stopEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
    return g_stopEvent != nullptr;
}

void Wh_ModAfterInit() {
    g_thread = CreateThread(nullptr, 0, Worker, nullptr, 0, nullptr);
}

void Wh_ModSettingsChanged() {
    LoadSettings();
}

void Wh_ModBeforeUninit() {
    SetEvent(g_stopEvent);
    if (g_thread) {
        WaitForSingleObject(g_thread, INFINITE);
        CloseHandle(g_thread);
    }
    g_restore = true;
    Apply();
}

void Wh_ModUninit() {
    CloseHandle(g_stopEvent);
}
#include "win32_host.hpp"

#ifndef WS_EX_NOREDIRECTIONBITMAP
#define WS_EX_NOREDIRECTIONBITMAP 0x00200000L
#endif

namespace dsr {

namespace {
struct FindShellData {
    HWND progman = nullptr;
    HWND shellView = nullptr;
    HWND workerW = nullptr;
};

BOOL CALLBACK EnumWindowsLegacyProc(HWND hwnd, LPARAM lp) {
    auto* data = reinterpret_cast<FindShellData*>(lp);
    HWND shell = FindWindowExW(hwnd, nullptr, L"SHELLDLL_DefView", nullptr);
    if (shell != nullptr) {
        data->shellView = shell;
        data->workerW = FindWindowExW(nullptr, hwnd, L"WorkerW", nullptr);
    }
    return TRUE;
}

typedef LONG(WINAPI* RtlGetVersionPtr)(PRTL_OSVERSIONINFOW);

DWORD GetWindowsBuildNumber() {
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) return 0;
    auto fn = reinterpret_cast<RtlGetVersionPtr>(GetProcAddress(ntdll, "RtlGetVersion"));
    if (!fn) return 0;
    RTL_OSVERSIONINFOW rovi{};
    rovi.dwOSVersionInfoSize = sizeof(rovi);
    if (fn(&rovi) == 0) {
        return rovi.dwBuildNumber;
    }
    return 0;
}
} // namespace

bool Win32DesktopHost::DetectWin11_24H2OrNewer(HWND progman) const {
    LONG_PTR exStyle = GetWindowLongPtrW(progman, GWL_EXSTYLE);
    if ((exStyle & WS_EX_NOREDIRECTIONBITMAP) != 0) {
        return true;
    }
    return GetWindowsBuildNumber() >= 26100;
}

HWND Win32DesktopHost::FindLegacyWorkerW(HWND progman) const {
    FindShellData data{};
    data.progman = progman;
    EnumWindows(EnumWindowsLegacyProc, reinterpret_cast<LPARAM>(&data));
    if (data.workerW) return data.workerW;

    // Fallback: WorkerW directly under Progman
    return FindWindowExW(progman, nullptr, L"WorkerW", nullptr);
}

bool Win32DesktopHost::Initialize(HINSTANCE hInst, const Callbacks& cb) {
    m_hInst = hInst;
    m_cb = cb;
    m_msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = m_hInst;
    wc.lpszClassName = L"DSRWallDesktopHostClass";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    m_virtualRect.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    m_virtualRect.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    m_virtualRect.right = m_virtualRect.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    m_virtualRect.bottom = m_virtualRect.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);

    int w = m_virtualRect.right - m_virtualRect.left;
    int h = m_virtualRect.bottom - m_virtualRect.top;

    HWND progman = FindWindowW(L"Progman", nullptr);
    m_isWin11_24H2 = progman ? DetectWin11_24H2OrNewer(progman) : false;

    DWORD exStyle = WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT;
    if (m_isWin11_24H2) {
        exStyle |= WS_EX_LAYERED;
    }

    m_hwnd = CreateWindowExW(
        exStyle,
        wc.lpszClassName,
        L"DSRWallHost",
        WS_POPUP,
        m_virtualRect.left,
        m_virtualRect.top,
        w,
        h,
        nullptr,
        nullptr,
        m_hInst,
        this
    );

    if (!m_hwnd) return false;

    if (m_isWin11_24H2) {
        SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
    }

    ReattachToDesktop();
    ShowWindow(m_hwnd, SW_SHOWNOACTIVATE);
    return true;
}

bool Win32DesktopHost::ReattachToDesktop() {
    if (!m_hwnd) return false;

    m_virtualRect.left = GetSystemMetrics(SM_XVIRTUALSCREEN);
    m_virtualRect.top = GetSystemMetrics(SM_YVIRTUALSCREEN);
    m_virtualRect.right = m_virtualRect.left + GetSystemMetrics(SM_CXVIRTUALSCREEN);
    m_virtualRect.bottom = m_virtualRect.top + GetSystemMetrics(SM_CYVIRTUALSCREEN);
    int w = m_virtualRect.right - m_virtualRect.left;
    int h = m_virtualRect.bottom - m_virtualRect.top;

    HWND progman = FindWindowW(L"Progman", nullptr);
    if (!progman) return false;

    DWORD_PTR result = 0;
    SendMessageTimeoutW(progman, 0x052C, 0xD, 0x1, SMTO_NORMAL, 1000, &result);
    SendMessageTimeoutW(progman, 0x052C, 0, 0, SMTO_NORMAL, 1000, &result);

    m_isWin11_24H2 = DetectWin11_24H2OrNewer(progman);

    auto applyChildWindowStyle = [&](bool useLayered) {
        LONG_PTR style = GetWindowLongPtrW(m_hwnd, GWL_STYLE);
        style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU);
        style |= WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
        SetWindowLongPtrW(m_hwnd, GWL_STYLE, style);

        LONG_PTR ex = GetWindowLongPtrW(m_hwnd, GWL_EXSTYLE);
        ex |= (WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW | WS_EX_TRANSPARENT);
        if (useLayered) {
            ex |= WS_EX_LAYERED;
        } else {
            ex &= ~static_cast<LONG_PTR>(WS_EX_LAYERED);
        }
        SetWindowLongPtrW(m_hwnd, GWL_EXSTYLE, ex);
        if (useLayered) {
            SetLayeredWindowAttributes(m_hwnd, 0, 255, LWA_ALPHA);
        }
    };

    auto mapOriginInParent = [&](HWND parentHwnd) -> POINT {
        POINT pt{ m_virtualRect.left, m_virtualRect.top };
        MapWindowPoints(nullptr, parentHwnd, &pt, 1);
        return pt;
    };

    if (m_isWin11_24H2) {
        applyChildWindowStyle(true);
        SetParent(m_hwnd, progman);

        HWND shellDefView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
        POINT pt = mapOriginInParent(progman);

        // Place m_hwnd immediately behind desktop icons (SHELLDLL_DefView)
        HWND insertAfter = shellDefView ? shellDefView : HWND_TOP;
        SetWindowPos(m_hwnd, insertAfter, pt.x, pt.y, w, h,
            SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);

        // Push Progman's child WorkerW wallpaper layer behind m_hwnd so Windows 11 24H2/25H2 reveals our live wallpaper
        HWND childWorker = nullptr;
        while ((childWorker = FindWindowExW(progman, childWorker, L"WorkerW", nullptr)) != nullptr) {
            if (childWorker != m_hwnd && FindWindowExW(childWorker, nullptr, L"SHELLDLL_DefView", nullptr) == nullptr) {
                SetWindowPos(childWorker, m_hwnd, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            }
        }
        if (shellDefView) {
            SetWindowPos(shellDefView, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        }

        m_hostMode = "Win11 24H2+ Layered";
        return true;
    }

    // Legacy Windows 10 / 11 23H2 WorkerW path (zero WS_EX_LAYERED overhead)
    HWND workerW = FindLegacyWorkerW(progman);
    if (workerW) {
        applyChildWindowStyle(false);
        SetParent(m_hwnd, workerW);
        POINT pt = mapOriginInParent(workerW);
        SetWindowPos(m_hwnd, HWND_TOP, pt.x, pt.y, w, h,
            SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
        m_hostMode = "Win10/11 WorkerW";
        return true;
    }

    applyChildWindowStyle(false);
    SetParent(m_hwnd, progman);
    HWND shellDefView = FindWindowExW(progman, nullptr, L"SHELLDLL_DefView", nullptr);
    POINT pt = mapOriginInParent(progman);
    SetWindowPos(m_hwnd, shellDefView ? shellDefView : HWND_BOTTOM, pt.x, pt.y, w, h,
        SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_FRAMECHANGED);
    m_hostMode = "Progman Fallback";
    return true;
}

void Win32DesktopHost::Shutdown() {
    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    UnregisterClassW(L"DSRWallDesktopHostClass", m_hInst);
}

LRESULT CALLBACK Win32DesktopHost::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Win32DesktopHost* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<Win32DesktopHost*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<Win32DesktopHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }
    if (self) return self->HandleMessage(msg, wp, lp);
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT Win32DesktopHost::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    if (m_msgTaskbarCreated != 0 && msg == m_msgTaskbarCreated) {
        ReattachToDesktop();
        if (m_cb.onDisplayChanged) m_cb.onDisplayChanged();
        return 0;
    }

    switch (msg) {
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
        ReattachToDesktop();
        if (m_cb.onDisplayChanged) m_cb.onDisplayChanged();
        return 0;

    case WM_POWERBROADCAST:
        if (m_cb.onPowerChanged) m_cb.onPowerChanged();
        return TRUE;

    case WM_SETTINGCHANGE:
        if (lp && wcscmp(reinterpret_cast<const wchar_t*>(lp), L"ImmersiveColorSet") == 0) {
            if (m_cb.onThemeChanged) m_cb.onThemeChanged();
        }
        return 0;

    case WM_NCHITTEST:
        return HTTRANSPARENT;

    case WM_ERASEBKGND:
        return 1;

    default:
        if (m_cb.onCustomMessage) {
            m_cb.onCustomMessage(msg, wp, lp);
        }
        return DefWindowProcW(m_hwnd, msg, wp, lp);
    }
}

} // namespace dsr

#pragma once
#include <windows.h>
#include <functional>
#include <string>

namespace dsr {

class Win32DesktopHost {
public:
    struct Callbacks {
        std::function<void()> onDisplayChanged;
        std::function<void()> onPowerChanged;
        std::function<void()> onThemeChanged;
        std::function<void(UINT, WPARAM, LPARAM)> onCustomMessage;
    };

    bool Initialize(HINSTANCE hInst, const Callbacks& cb);
    void Shutdown();

    bool ReattachToDesktop();
    HWND GetHwnd() const { return m_hwnd; }
    std::string GetHostModeName() const { return m_hostMode; }
    RECT GetVirtualDesktopRect() const { return m_virtualRect; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    bool DetectWin11_24H2OrNewer(HWND progman) const;
    HWND FindLegacyWorkerW(HWND progman) const;

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    UINT m_msgTaskbarCreated = 0;
    Callbacks m_cb;
    RECT m_virtualRect{};
    bool m_isWin11_24H2 = false;
    std::string m_hostMode = "Uninitialized";
};

} // namespace dsr

#pragma once
#include <windows.h>
#include <shellapi.h>
#include <functional>
#include <string>
#include "../common/config.hpp"

namespace dsr {

class TrayAndHotkeyManager {
public:
    struct Callbacks {
        std::function<void()> onOpenStudio;
        std::function<void()> onNextWallpaper;
        std::function<void()> onToggleMute;
        std::function<void()> onToggleBoost;
        std::function<void()> onTogglePauseOnGame;
        std::function<void()> onTogglePause;
        std::function<void()> onQuit;
    };

    bool Initialize(HINSTANCE hInst, const DSRConfig& cfg, const Callbacks& cb);
    void UpdateHotkeys(const DSRConfig& cfg);
    void UpdateState(bool muted, bool boost, bool paused, bool pauseOnGame);
    void Shutdown();
    HWND GetMessageHwnd() const { return m_hwnd; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void ShowContextMenu();
    static bool ParseHotkey(const std::string& text, UINT& outMods, UINT& outVk);

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    NOTIFYICONDATAW m_nid{};
    Callbacks m_cb;
    bool m_muted = true;
    bool m_boost = false;
    bool m_paused = false;
    bool m_pauseOnGame = false;

    static constexpr UINT WM_TRAY_CALLBACK = WM_APP + 42;
    enum MenuId : UINT {
        ID_OPEN_STUDIO = 1001,
        ID_NEXT_WALLPAPER = 1002,
        ID_TOGGLE_BOOST = 1003,
        ID_TOGGLE_MUTE = 1004,
        ID_TOGGLE_PAUSE = 1005,
        ID_TOGGLE_PAUSE_GAME = 1006,
        ID_QUIT = 1099
    };
    enum HotkeyId : int {
        HK_NEXT = 1,
        HK_MUTE = 2,
        HK_BOOST = 3,
        HK_STUDIO = 4
    };
};

} // namespace dsr

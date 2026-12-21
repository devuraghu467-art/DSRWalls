#include "tray_icon.hpp"
#include <shellapi.h>
#include <cctype>
#include <sstream>

namespace dsr {

bool TrayAndHotkeyManager::ParseHotkey(const std::string& text, UINT& outMods, UINT& outVk) {
    outMods = MOD_NOREPEAT;
    outVk = 0;
    std::stringstream ss(text);
    std::string tok;
    while (std::getline(ss, tok, '+')) {
        std::string low;
        for (char c : tok) {
            if (!std::isspace(static_cast<unsigned char>(c)))
                low.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(c))));
        }
        if (low == "ctrl" || low == "control") outMods |= MOD_CONTROL;
        else if (low == "alt") outMods |= MOD_ALT;
        else if (low == "shift") outMods |= MOD_SHIFT;
        else if (low == "win") outMods |= MOD_WIN;
        else if (low == "right") outVk = VK_RIGHT;
        else if (low == "left") outVk = VK_LEFT;
        else if (low == "up") outVk = VK_UP;
        else if (low == "down") outVk = VK_DOWN;
        else if (low == "space") outVk = VK_SPACE;
        else if (low.size() == 1 && std::isalnum(static_cast<unsigned char>(low[0]))) {
            outVk = static_cast<UINT>(std::toupper(static_cast<unsigned char>(low[0])));
        }
    }
    return outVk != 0;
}

bool TrayAndHotkeyManager::Initialize(HINSTANCE hInst, const DSRConfig& cfg, const Callbacks& cb) {
    m_hInst = hInst;
    m_cb = cb;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = m_hInst;
    wc.lpszClassName = L"DSRWallTrayMsgClass";
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(0, wc.lpszClassName, L"DSRWallTray", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, m_hInst, this);
    if (!m_hwnd) return false;

    m_nid.cbSize = sizeof(m_nid);
    m_nid.hWnd = m_hwnd;
    m_nid.uID = 1;
    m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    m_nid.uCallbackMessage = WM_TRAY_CALLBACK;
    m_nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(m_nid.szTip, L"DSRWall (Live Wallpaper Engine)");
    Shell_NotifyIconW(NIM_ADD, &m_nid);

    UpdateHotkeys(cfg);
    return true;
}

void TrayAndHotkeyManager::UpdateHotkeys(const DSRConfig& cfg) {
    if (!m_hwnd) return;
    UnregisterHotKey(m_hwnd, HK_NEXT);
    UnregisterHotKey(m_hwnd, HK_MUTE);
    UnregisterHotKey(m_hwnd, HK_BOOST);
    UnregisterHotKey(m_hwnd, HK_STUDIO);

    UINT mods = 0, vk = 0;
    if (ParseHotkey(cfg.hotkeyNext, mods, vk)) RegisterHotKey(m_hwnd, HK_NEXT, mods, vk);
    if (ParseHotkey(cfg.hotkeyMute, mods, vk)) RegisterHotKey(m_hwnd, HK_MUTE, mods, vk);
    if (ParseHotkey(cfg.hotkeyBoost, mods, vk)) RegisterHotKey(m_hwnd, HK_BOOST, mods, vk);
    if (ParseHotkey(cfg.hotkeyStudio, mods, vk)) RegisterHotKey(m_hwnd, HK_STUDIO, mods, vk);
}

void TrayAndHotkeyManager::UpdateState(bool muted, bool boost, bool paused, bool pauseOnGame) {
    m_muted = muted;
    m_boost = boost;
    m_paused = paused;
    m_pauseOnGame = pauseOnGame;
}

void TrayAndHotkeyManager::Shutdown() {
    if (m_hwnd) {
        UnregisterHotKey(m_hwnd, HK_NEXT);
        UnregisterHotKey(m_hwnd, HK_MUTE);
        UnregisterHotKey(m_hwnd, HK_BOOST);
        UnregisterHotKey(m_hwnd, HK_STUDIO);
        Shell_NotifyIconW(NIM_DELETE, &m_nid);
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    UnregisterClassW(L"DSRWallTrayMsgClass", m_hInst);
}

void TrayAndHotkeyManager::ShowContextMenu() {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, ID_OPEN_STUDIO, L"Open DSRWall Studio");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_NEXT_WALLPAPER, L"Next Wallpaper");
    AppendMenuW(menu, MF_STRING | (m_boost ? MF_CHECKED : 0), ID_TOGGLE_BOOST, L"Eco Cool Mode (30 FPS)");
    AppendMenuW(menu, MF_STRING | (m_pauseOnGame ? MF_CHECKED : 0), ID_TOGGLE_PAUSE_GAME, L"Stop Wallpaper While Gaming");
    AppendMenuW(menu, MF_STRING | (m_muted ? MF_CHECKED : 0), ID_TOGGLE_MUTE, L"Mute Wallpaper Audio");
    AppendMenuW(menu, MF_STRING | (m_paused ? MF_CHECKED : 0), ID_TOGGLE_PAUSE, L"Pause Playback");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, ID_QUIT, L"Quit DSRWall");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(m_hwnd);
    UINT cmd = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0, m_hwnd, nullptr);
    DestroyMenu(menu);

    switch (cmd) {
    case ID_OPEN_STUDIO: if (m_cb.onOpenStudio) m_cb.onOpenStudio(); break;
    case ID_NEXT_WALLPAPER: if (m_cb.onNextWallpaper) m_cb.onNextWallpaper(); break;
    case ID_TOGGLE_BOOST: if (m_cb.onToggleBoost) m_cb.onToggleBoost(); break;
    case ID_TOGGLE_PAUSE_GAME: if (m_cb.onTogglePauseOnGame) m_cb.onTogglePauseOnGame(); break;
    case ID_TOGGLE_MUTE: if (m_cb.onToggleMute) m_cb.onToggleMute(); break;
    case ID_TOGGLE_PAUSE: if (m_cb.onTogglePause) m_cb.onTogglePause(); break;
    case ID_QUIT: if (m_cb.onQuit) m_cb.onQuit(); break;
    default: break;
    }
}

LRESULT CALLBACK TrayAndHotkeyManager::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    TrayAndHotkeyManager* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<TrayAndHotkeyManager*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<TrayAndHotkeyManager*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self) {
        if (msg == WM_TRAY_CALLBACK) {
            if (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU) {
                self->ShowContextMenu();
                return 0;
            }
            if (lp == WM_LBUTTONDBLCLK) {
                if (self->m_cb.onOpenStudio) self->m_cb.onOpenStudio();
                return 0;
            }
        } else if (msg == WM_HOTKEY) {
            switch (wp) {
            case HK_NEXT: if (self->m_cb.onNextWallpaper) self->m_cb.onNextWallpaper(); break;
            case HK_MUTE: if (self->m_cb.onToggleMute) self->m_cb.onToggleMute(); break;
            case HK_BOOST: if (self->m_cb.onToggleBoost) self->m_cb.onToggleBoost(); break;
            case HK_STUDIO: if (self->m_cb.onOpenStudio) self->m_cb.onOpenStudio(); break;
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace dsr

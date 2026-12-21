#include "power_manager.hpp"
#include <dwmapi.h>
#include <shellapi.h>
#include <algorithm>
#include <cctype>
#include <vector>

namespace dsr {

bool PowerManager::IsWindowsDarkMode() {
    DWORD val = 0;
    DWORD sz = sizeof(val);
    if (RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &val, &sz) == ERROR_SUCCESS) {
        return val == 0;
    }
    return true;
}

bool PowerManager::IsNightTime(int dayHour, int nightHour) {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    int h = static_cast<int>(st.wHour);
    if (nightHour > dayHour) {
        return (h >= nightHour || h < dayHour);
    }
    return (h >= nightHour && h < dayHour);
}

namespace {
struct OcclusionCtx {
    const std::vector<std::string>* whitelist = nullptr;
    bool checkFullscreen = false;
    bool checkMaximized = false;
    bool foundOccluding = false;
};

std::string ToLowerAscii(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool IsProcessWhitelisted(HWND hwnd, const std::vector<std::string>& wl) {
    if (wl.empty()) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!pid) return false;

    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return false;
    wchar_t path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    bool matched = false;
    if (QueryFullProcessImageNameW(hProc, 0, path, &len)) {
        std::wstring wp(path, len);
        size_t slash = wp.find_last_of(L"\\/");
        std::wstring exeW = (slash != std::wstring::npos) ? wp.substr(slash + 1) : wp;
        std::string exe = ToLowerAscii(WideToUtf8(exeW));
        for (const auto& entry : wl) {
            if (ToLowerAscii(entry) == exe) {
                matched = true;
                break;
            }
        }
    }
    CloseHandle(hProc);
    return matched;
}

BOOL CALLBACK OcclusionEnumProc(HWND hwnd, LPARAM lp) {
    auto* ctx = reinterpret_cast<OcclusionCtx*>(lp);
    if (!IsWindowVisible(hwnd) || IsIconic(hwnd)) return TRUE;

    LONG ex = GetWindowLongW(hwnd, GWL_EXSTYLE);
    if (ex & WS_EX_TOOLWINDOW) return TRUE;

    BOOL cloaked = FALSE;
    DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked));
    if (cloaked) return TRUE;

    wchar_t cls[64]{};
    GetClassNameW(hwnd, cls, 64);
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 ||
        wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"DSRWallDesktopHostClass") == 0) {
        return TRUE;
    }

    if (ctx->whitelist && IsProcessWhitelisted(hwnd, *ctx->whitelist)) {
        return TRUE;
    }

    HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) return TRUE;

    RECT wr{};
    GetWindowRect(hwnd, &wr);

    bool coversScreen = (wr.left <= mi.rcMonitor.left + 2 &&
                         wr.top <= mi.rcMonitor.top + 2 &&
                         wr.right >= mi.rcMonitor.right - 2 &&
                         wr.bottom >= mi.rcMonitor.bottom - 2);
    if (ctx->checkFullscreen && coversScreen) {
        ctx->foundOccluding = true;
        return FALSE;
    }
    if (ctx->checkMaximized && IsZoomed(hwnd)) {
        ctx->foundOccluding = true;
        return FALSE;
    }
    return TRUE;
}
} // namespace

bool PowerManager::IsOccludedByActiveApp(const PowerSettings& ps) const {
    OcclusionCtx ctx;
    ctx.whitelist = &ps.occlusionWhitelist;
    ctx.checkFullscreen = ps.pauseOnFullscreen;
    ctx.checkMaximized = ps.pauseOnMaximized;
    EnumWindows(OcclusionEnumProc, reinterpret_cast<LPARAM>(&ctx));
    return ctx.foundOccluding;
}

bool PowerManager::IsGameRunning(const PowerSettings& ps) const {
    // 1. Native Windows Shell notification query catches exclusive D3D/Vulkan/OpenGL fullscreen games
    QUERY_USER_NOTIFICATION_STATE quns = QUNS_ACCEPTS_NOTIFICATIONS;
    if (SUCCEEDED(SHQueryUserNotificationState(&quns))) {
        if (quns == QUNS_RUNNING_D3D_FULL_SCREEN || quns == QUNS_BUSY) {
            return true;
        }
    }

    // 2. Borderless fullscreen game check on foreground window (zero heavy process enumeration)
    HWND fg = GetForegroundWindow();
    if (!fg || !IsWindowVisible(fg) || IsIconic(fg)) return false;

    DWORD pid = 0;
    GetWindowThreadProcessId(fg, &pid);
    if (pid == 0 || pid == GetCurrentProcessId()) return false;

    wchar_t cls[64]{};
    GetClassNameW(fg, cls, 64);
    if (wcscmp(cls, L"Progman") == 0 || wcscmp(cls, L"WorkerW") == 0 ||
        wcscmp(cls, L"Shell_TrayWnd") == 0 || wcscmp(cls, L"DSRWallDesktopHostClass") == 0 ||
        wcscmp(cls, L"DSRWallStudioWindowClass") == 0) {
        return false;
    }

    if (IsProcessWhitelisted(fg, ps.occlusionWhitelist)) return false;

    // Ignore common desktop shells/browsers/IDEs in borderless check unless truly exclusive D3D (handled above)
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (hProc) {
        wchar_t path[MAX_PATH]{};
        DWORD len = MAX_PATH;
        bool skipNonGame = false;
        if (QueryFullProcessImageNameW(hProc, 0, path, &len)) {
            std::wstring wp(path, len);
            size_t slash = wp.find_last_of(L"\\/");
            std::wstring exeW = (slash != std::wstring::npos) ? wp.substr(slash + 1) : wp;
            std::string exe = ToLowerAscii(WideToUtf8(exeW));
            if (exe == "explorer.exe" || exe == "chrome.exe" || exe == "msedge.exe" ||
                exe == "firefox.exe" || exe == "brave.exe" || exe == "code.exe" ||
                exe == "devenv.exe" || exe == "vlc.exe" || exe == "mpc-hc64.exe") {
                skipNonGame = true;
            }
        }
        CloseHandle(hProc);
        if (skipNonGame) return false;
    }

    HMONITOR mon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(mon, &mi)) return false;

    RECT wr{};
    GetWindowRect(fg, &wr);
    bool coversMonitor = (wr.left <= mi.rcMonitor.left + 2 &&
                          wr.top <= mi.rcMonitor.top + 2 &&
                          wr.right >= mi.rcMonitor.right - 2 &&
                          wr.bottom >= mi.rcMonitor.bottom - 2);
    if (!coversMonitor) return false;

    // Borderless fullscreen games omit standard WS_CAPTION window chrome
    LONG style = GetWindowLongW(fg, GWL_STYLE);
    return (style & WS_CAPTION) == 0;
}

EffectivePowerState PowerManager::Evaluate(const DSRConfig& cfg, float requestedRenderScale) {
    EffectivePowerState state;
    state.effectiveRenderScale = requestedRenderScale;
    state.isWindowsDarkTheme = IsWindowsDarkMode();
    state.isNightHours = IsNightTime(cfg.automation.dayStartHour, cfg.automation.nightStartHour);

    SYSTEM_POWER_STATUS sps{};
    if (GetSystemPowerStatus(&sps)) {
        state.onBattery = (sps.ACLineStatus == 0);
        state.batteryPercent = (sps.BatteryLifePercent <= 100) ? sps.BatteryLifePercent : 100;
        state.energySaver = (sps.SystemStatusFlag & 1) != 0;
    }

    if (cfg.power.performanceBoost) {
        state.effectiveFpsCap = cfg.power.boostFpsCap;
        SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS);
    } else {
        SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
    }

    if (state.onBattery && cfg.power.autoBatteryProfile) {
        uint32_t cap = cfg.power.batteryFpsCap;
        if (state.effectiveFpsCap == 0 || cap < state.effectiveFpsCap) {
            state.effectiveFpsCap = cap;
        }
        state.effectiveRenderScale = (std::min)(state.effectiveRenderScale, cfg.power.batteryRenderScale);
        state.extraBrightnessOffset = cfg.power.batteryBrightnessOffset;

        if (state.batteryPercent <= cfg.power.lowBatteryThreshold) {
            if (cfg.power.pauseBelowLowBattery) {
                state.shouldPause = true;
            } else {
                state.effectiveFpsCap = (std::min)(
                    state.effectiveFpsCap ? state.effectiveFpsCap : cfg.power.lowBatteryFpsCap,
                    cfg.power.lowBatteryFpsCap);
            }
        }
    }

    if (state.energySaver && cfg.power.pauseOnEnergySaver) {
        state.shouldPause = true;
    }

    // Always-On Default: NEVER pause on regular windows unless opted-in
    if (!cfg.power.alwaysOnDefault && (cfg.power.pauseOnFullscreen || cfg.power.pauseOnMaximized)) {
        ULONGLONG now = GetTickCount64();
        if (now - m_lastOcclusionCheckTick >= 500) {
            m_cachedOccluded = IsOccludedByActiveApp(cfg.power);
            m_lastOcclusionCheckTick = now;
        }
        if (m_cachedOccluded) {
            state.shouldPause = true;
        }
    }

    // Stop Wallpaper When Game Is Running toggle (works even with Always-On enabled)
    if (cfg.power.pauseWhenGameRunning) {
        ULONGLONG now = GetTickCount64();
        if (now - m_lastGameCheckTick >= 750) {
            m_cachedGameRunning = IsGameRunning(cfg.power);
            m_lastGameCheckTick = now;
        }
        if (m_cachedGameRunning) {
            state.gameRunning = true;
            state.shouldPause = true;
        }
    }

    return state;
}

} // namespace dsr

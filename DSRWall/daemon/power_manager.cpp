#include "power_manager.hpp"
#include <dwmapi.h>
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

    // Always-On Default: NEVER pause on window focus/maximize unless explicitly opted-in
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

    return state;
}

} // namespace dsr

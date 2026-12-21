#pragma once
#include <windows.h>
#include "../common/config.hpp"

namespace dsr {

struct EffectivePowerState {
    bool onBattery = false;
    uint32_t batteryPercent = 100;
    bool energySaver = false;
    bool gameRunning = false;
    bool shouldPause = false;
    uint32_t effectiveFpsCap = 0; // 0 = follow display preset
    float effectiveRenderScale = 1.0f;
    float extraBrightnessOffset = 0.0f;
    bool isNightHours = false;
    bool isWindowsDarkTheme = true;
};

class PowerManager {
public:
    EffectivePowerState Evaluate(const DSRConfig& cfg, float requestedRenderScale);
    static bool IsWindowsDarkMode();
    static bool IsNightTime(int dayHour, int nightHour);

private:
    bool IsOccludedByActiveApp(const PowerSettings& ps) const;
    bool IsGameRunning(const PowerSettings& ps) const;
    ULONGLONG m_lastOcclusionCheckTick = 0;
    bool m_cachedOccluded = false;
    ULONGLONG m_lastGameCheckTick = 0;
    bool m_cachedGameRunning = false;
};

} // namespace dsr

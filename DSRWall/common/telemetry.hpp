#pragma once
#include <cstdint>

namespace dsr {

#pragma pack(push, 1)
struct TelemetrySnapshot {
    uint32_t version = 1;
    double daemonPrivateRamMB = 0.0;
    double daemonWorkingSetMB = 0.0;
    double gpuDedicatedVramMB = 0.0;
    double gpuSharedVramMB = 0.0;
    double gpuVideoEnginePct = 0.0;

    float currentFps = 0.0f;
    float targetFps = 60.0f;
    float frameTimeMs = 0.0f;
    uint64_t droppedFrames = 0;
    uint64_t totalFrames = 0;

    uint32_t outputWidth = 0;
    uint32_t outputHeight = 0;
    uint32_t sourceWidth = 0;
    uint32_t sourceHeight = 0;
    uint32_t monitorCount = 1;
    uint32_t activeMonitorIndex = 0;

    uint8_t hardwareDecode = 1;
    uint8_t alwaysOn = 1;
    uint8_t performanceBoost = 0;
    uint8_t onBattery = 0;
    uint32_t batteryPercent = 100;
    uint8_t paused = 0;
    uint8_t gamePaused = 0;
    uint8_t muted = 1;
    uint8_t audioReactiveActive = 0;
    float currentAudioEnergy = 0.0f;

    uint64_t positionMs = 0;
    uint64_t durationMs = 0;
    uint32_t bitrateKbps = 0;

    char codecName[32] = "Idle";
    char activeWallpaperPath[260] = "";
    char efficiencyRating[16] = "Ultra-Light";
    char winHostMode[32] = "Initializing";
};
#pragma pack(pop)

} // namespace dsr

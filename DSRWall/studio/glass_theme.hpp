#pragma once
#include <windows.h>
#include <d3d11.h>
#include <imgui.h>
#include <array>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "../common/config.hpp"
#include "../common/telemetry.hpp"

#include "scene_previewer.hpp"

namespace dsr {

// Critically-damped spring / exponential dt-independent interpolator
struct SpringFloat {
    float value = 0.0f;
    float target = 0.0f;
    float velocity = 0.0f;

    void Snap(float v) { value = target = v; velocity = 0.0f; }
    float Update(float dt, float stiffness = 180.0f, float damping = 22.0f);
};

struct MonitorDisplayInfo {
    uint32_t index = 0;
    uint32_t width = 1920;
    uint32_t height = 1080;
    uint32_t refreshHz = 60;
    std::string name;
};

struct FfmpegAsyncStatus {
    std::atomic<bool> running{ false };
    std::mutex mtx;
    std::string text = "Idle";
};

struct StudioState {
    DSRConfig config;
    TelemetrySnapshot telemetry;
    ID3D11Device* d3dDevice = nullptr;
    StudioScenePreviewer* previewer = nullptr;
    HWND hwnd = nullptr;

    // IPC callbacks into background --engine process
    std::function<void(const DSRConfig&)> onApplyConfig;
    std::function<void()> onNextWallpaper;
    std::function<void()> onTrimMemory;

    int activeTab = 0; // 0=Wallpapers, 1=Playback & Cooling, 2=Telemetry & Settings
    float totalTimeSec = 0.0f;
    SpringFloat navIndicatorY;
    SpringFloat tabFadeAlpha;
    std::array<float, 64> hoverAnim{};

    // Library UI state
    char searchBuf[128] = "";
    std::string activeTagFilter = "All";
    bool daemonOnline = true;
    ULONGLONG lastTelemetryPollTick = 0;

    // Telemetry sparkline ring buffers
    std::deque<float> fpsHistory;
    std::deque<float> frameTimeHistory;
    std::deque<float> ramHistory;

    // Detected monitors
    std::vector<MonitorDisplayInfo> monitors;

    // FFmpeg optimizer async status (lifetime-safe across window close)
    std::shared_ptr<FfmpegAsyncStatus> ffmpegJob = std::make_shared<FfmpegAsyncStatus>();

    // Unsaved config dirty flag
    bool configDirty = false;

    WallpaperItem* GetActiveWallpaper();
    void ApplyAndSync();
    void RefreshMonitors();
};

namespace theme {
inline constexpr ImU32 kObsidianBase     = IM_COL32(9, 6, 18, 240);
inline constexpr ImU32 kObsidianDeep     = IM_COL32(21, 15, 41, 220);
inline constexpr ImU32 kGlassCardBg      = IM_COL32(21, 15, 41, 185);
inline constexpr ImU32 kGlassCardHover   = IM_COL32(32, 22, 62, 210);
inline constexpr ImU32 kSpecularBorder   = IM_COL32(216, 180, 254, 48);
inline constexpr ImU32 kPurplePrimary    = IM_COL32(147, 51, 234, 255);  // #9333EA
inline constexpr ImU32 kPurpleBright     = IM_COL32(168, 85, 247, 255);  // #A855F7
inline constexpr ImU32 kNeonOrchid       = IM_COL32(192, 132, 252, 255); // #C084FC
inline constexpr ImU32 kSoftIndigo       = IM_COL32(99, 102, 241, 255);  // #6366F1
inline constexpr ImU32 kEmerald          = IM_COL32(16, 185, 129, 255);  // #10B981
inline constexpr ImU32 kAmber            = IM_COL32(245, 158, 11, 255);  // #F59E0B
inline constexpr ImU32 kRose             = IM_COL32(244, 63, 94, 255);   // #F43F5E
inline constexpr ImU32 kTextPrimary      = IM_COL32(245, 243, 255, 255);
inline constexpr ImU32 kTextMuted        = IM_COL32(186, 174, 218, 210);

void ApplyImGuiPurpleGlassStyle();
void DrawAmbientLiquidOrbs(ImDrawList* dl, ImVec2 origin, ImVec2 size, float timeSec);
void DrawVectorIcon(ImDrawList* dl, int iconIndex, ImVec2 center, float radius, ImU32 col);

bool BeginGlassCard(const char* id, const char* title = nullptr, ImVec2 size = ImVec2(0, 0), bool hoverGlow = false);
void EndGlassCard();

bool GlassToggle(const char* label, bool* v, const char* hint = nullptr);
bool GlassButton(const char* label, ImVec2 size = ImVec2(0, 0), bool primary = false);
void StatusPill(const char* text, ImU32 dotColor, ImU32 bgTint = IM_COL32(21, 15, 41, 200));
void DrawSparkline(const char* label, const std::deque<float>& values, float minVal, float maxVal, ImU32 lineCol, ImVec2 size);
} // namespace theme

// Tab renderers
void RenderLibraryTab(StudioState& st);
void RenderEditorTab(StudioState& st);
void RenderDisplayFpsTab(StudioState& st);
void RenderAutomationTab(StudioState& st);
void RenderTelemetryTab(StudioState& st);
void RenderSettingsTab(StudioState& st);
void FreeStudioThumbnails();
void AddMediaFilesToLibrary(StudioState& st, const std::vector<std::wstring>& files);
void OpenMediaFileDialog(StudioState& st);

} // namespace dsr

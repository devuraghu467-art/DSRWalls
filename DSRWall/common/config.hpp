#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace dsr {

enum class ResolutionPreset : int {
    NativeMax = 0,
    UHD_4K = 1,
    QHD_1440 = 2,
    FHD_1080 = 3,
    HD_720 = 4,
    Custom = 5
};

enum class ScaleFilter : int {
    Bilinear = 0,
    Bicubic = 1,
    Lanczos = 2
};

enum class FitMode : int {
    Cover = 0,
    Contain = 1,
    Stretch = 2,
    Tile = 3
};

enum class MultiMonitorMode : int {
    Mirror = 0,
    Independent = 1,
    Spanned = 2
};

enum class LoopMode : int {
    Seamless = 0,
    PingPong = 1
};

struct DisplaySettings {
    ResolutionPreset resPreset = ResolutionPreset::NativeMax;
    uint32_t customWidth = 3840;
    uint32_t customHeight = 2160;
    float renderScale = 1.0f;       // 0.50 .. 1.50
    ScaleFilter scaleFilter = ScaleFilter::Bilinear;
    float casSharpness = 0.25f;     // 0.00 .. 1.00
    uint32_t targetFps = 30;        // 0 = Monitor Native, default 30 FPS for ultra-low heat/battery
    float playbackSpeed = 1.0f;     // 0.25 .. 2.00
    bool vsync = true;
    bool hdr10Bit = false;
};

struct VisualSettings {
    float brightness = 0.0f;        // -0.5 .. 0.5
    float contrast = 1.0f;          // 0.5 .. 2.0
    float saturation = 1.0f;        // 0.0 .. 2.0
    float temperature = 0.0f;       // -1.0 .. 1.0
    float tint = 0.0f;              // -1.0 .. 1.0
    float hueShift = 0.0f;          // -180 .. 180
    float vignette = 0.12f;         // 0.0 .. 1.0

    FitMode fitMode = FitMode::Cover;
    float zoom = 1.0f;              // 0.5 .. 3.0
    float panX = 0.0f;              // -1.0 .. 1.0
    float panY = 0.0f;              // -1.0 .. 1.0

    bool autoDimNight = false;
    bool autoDimDarkTheme = false;
    float nightDimAmount = 0.25f;

    bool readabilityZone = false;
    float readabilityStrength = 0.45f;

    bool parallaxEnabled = false;   // Opt-in
    float parallaxStrength = 0.025f;

    bool clockOverlay = false;      // Opt-in
    float clockOpacity = 0.85f;

    bool audioReactive = false;     // Opt-in (unloaded when false)
    float audioReactiveIntensity = 0.40f;
};

struct WallpaperItem {
    std::string id;
    std::string path;
    std::string title;
    std::vector<std::string> tags;
    bool favorite = false;

    uint64_t trimStartMs = 0;
    uint64_t trimEndMs = 0;         // 0 = full duration
    LoopMode loopMode = LoopMode::Seamless;
    float volume = 0.0f;            // Muted by default

    VisualSettings visuals;
    DisplaySettings display;

    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t fps = 0;
    uint32_t bitrateKbps = 0;
    std::string codec = "H.264";
    int builtinSceneIndex = -1;     // 0..35 for embedded GPU shader scenes; -1 for local .mp4/image
};

struct PowerSettings {
    bool alwaysOnDefault = true;      // True Always-On No-Pause default
    bool pauseWhenGameRunning = false; // Stop wallpaper automatically while a game is running
    bool pauseOnFullscreen = false;   // Opt-in
    bool pauseOnMaximized = false;    // Opt-in
    std::vector<std::string> occlusionWhitelist = { "obs64.exe", "Discord.exe", "NVIDIA Overlay.exe" };

    bool performanceBoost = false;
    uint32_t boostFpsCap = 30;

    bool autoBatteryProfile = true;
    uint32_t batteryFpsCap = 30;
    float batteryRenderScale = 0.75f;
    float batteryBrightnessOffset = -0.06f;

    uint32_t lowBatteryThreshold = 20;
    uint32_t lowBatteryFpsCap = 24;
    bool pauseBelowLowBattery = false;
    bool pauseOnEnergySaver = false;
};

struct AudioSettings {
    bool mutedByDefault = true;
    float masterVolume = 0.0f;
    bool autoDuckOnOtherAudio = true;
    bool fadeTransitions = true;
};

struct AutomationSettings {
    bool playlistEnabled = false;
    bool shuffle = false;
    uint32_t cycleIntervalMinutes = 15;
    bool cycleOnStartup = false;

    bool dayNightSchedule = false;
    int dayStartHour = 7;
    int nightStartHour = 19;
    std::string dayWallpaperId;
    std::string nightWallpaperId;

    bool syncWithWindowsTheme = false;
    std::string lightThemeWallpaperId;
    std::string darkThemeWallpaperId;

    std::string ffmpegPath;
};

struct MonitorBinding {
    uint32_t monitorIndex = 0;
    std::string wallpaperId;
    float bezelCompensationPx = 0.0f;
};

struct DSRConfig {
    MultiMonitorMode multiMonitorMode = MultiMonitorMode::Mirror;
    std::string activeWallpaperId;
    std::vector<MonitorBinding> monitorBindings;
    std::vector<WallpaperItem> library;
    PowerSettings power;
    AudioSettings audio;
    AutomationSettings automation;

    bool portableMode = false;
    bool startWithWindows = false;
    bool frame1StaticSync = false;

    std::string hotkeyNext = "Ctrl+Alt+Right";
    std::string hotkeyMute = "Ctrl+Alt+M";
    std::string hotkeyBoost = "Ctrl+Alt+B";
    std::string hotkeyStudio = "Ctrl+Alt+S";
};

std::wstring GetExeDirectory();
std::wstring ResolveDataDirectory(bool* outPortable = nullptr);
std::wstring GetConfigFilePath();
std::wstring GetThumbCacheDirectory();

bool LoadConfig(DSRConfig& cfg);
bool SaveConfig(const DSRConfig& cfg);

bool ExportDSRPack(const std::wstring& filePath, const WallpaperItem& item);
bool ImportDSRPack(const std::wstring& filePath, WallpaperItem& outItem);

std::string ComputeEfficiencyRating(uint32_t width, uint32_t height, uint32_t fps, uint32_t bitrateKbps, const std::string& codec);
std::string MakeWallpaperId(const std::string& path);
void SeedBuiltinWallpapers(DSRConfig& cfg);

std::string WideToUtf8(const std::wstring& w);
std::wstring Utf8ToWide(const std::string& s);

} // namespace dsr

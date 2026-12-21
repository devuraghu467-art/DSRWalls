#include "config.hpp"
#include "builtin_catalog.hpp"
#include <windows.h>
#include <shlobj.h>
#include <nlohmann/json.hpp>
#include <filesystem>
#include <fstream>
#include <functional>
#include <sstream>
#include <iomanip>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace dsr {

std::string WideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    int sz = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out(sz, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), out.data(), sz, nullptr, nullptr);
    return out;
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int sz = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring out(sz, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), sz);
    return out;
}

std::wstring GetExeDirectory() {
    wchar_t buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    return fs::path(buf).parent_path().wstring();
}

std::wstring ResolveDataDirectory(bool* outPortable) {
    fs::path exeDir = GetExeDirectory();
    if (fs::exists(exeDir / L"portable.flag")) {
        if (outPortable) *outPortable = true;
        fs::path dataDir = exeDir / L"data";
        std::error_code ec;
        fs::create_directories(dataDir, ec);
        return dataDir.wstring();
    }
    if (outPortable) *outPortable = false;
    wchar_t localAppData[MAX_PATH]{};
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, localAppData))) {
        fs::path dataDir = fs::path(localAppData) / L"DSRWall";
        std::error_code ec;
        fs::create_directories(dataDir, ec);
        return dataDir.wstring();
    }
    return exeDir.wstring();
}

std::wstring GetConfigFilePath() {
    return (fs::path(ResolveDataDirectory()) / L"config.json").wstring();
}

std::wstring GetThumbCacheDirectory() {
    fs::path p = fs::path(ResolveDataDirectory()) / L"thumbs";
    std::error_code ec;
    fs::create_directories(p, ec);
    return p.wstring();
}

std::string MakeWallpaperId(const std::string& path) {
    size_t h = std::hash<std::string>{}(path);
    std::ostringstream oss;
    oss << std::hex << std::setw(16) << std::setfill('0') << h;
    return oss.str();
}

std::string ComputeEfficiencyRating(uint32_t width, uint32_t height, uint32_t fps, uint32_t bitrateKbps, const std::string& codec) {
    double score = 0.0;
    uint64_t pixels = static_cast<uint64_t>(width) * height;
    if (pixels > 3840ULL * 2160ULL) score += 2.5;
    else if (pixels >= 3840ULL * 2160ULL) score += 1.5;
    else if (pixels >= 2560ULL * 1440ULL) score += 0.8;

    if (fps > 90) score += 1.2;
    else if (fps > 60) score += 0.6;

    if (bitrateKbps > 35000) score += 1.5;
    else if (bitrateKbps > 15000) score += 0.7;

    if (codec.find("SW") != std::string::npos || codec.find("VP9") != std::string::npos) {
        score += 1.0;
    }

    if (score <= 1.5) return "Ultra-Light";
    if (score <= 3.0) return "Balanced";
    return "Heavy";
}

static json DisplayToJson(const DisplaySettings& d) {
    return {
        {"resPreset", (int)d.resPreset},
        {"customWidth", d.customWidth},
        {"customHeight", d.customHeight},
        {"renderScale", d.renderScale},
        {"scaleFilter", (int)d.scaleFilter},
        {"casSharpness", d.casSharpness},
        {"targetFps", d.targetFps},
        {"playbackSpeed", d.playbackSpeed},
        {"vsync", d.vsync},
        {"hdr10Bit", d.hdr10Bit}
    };
}

static void DisplayFromJson(const json& j, DisplaySettings& d) {
    d.resPreset = (ResolutionPreset)j.value("resPreset", (int)d.resPreset);
    d.customWidth = j.value("customWidth", d.customWidth);
    d.customHeight = j.value("customHeight", d.customHeight);
    d.renderScale = j.value("renderScale", d.renderScale);
    d.scaleFilter = (ScaleFilter)j.value("scaleFilter", (int)d.scaleFilter);
    d.casSharpness = j.value("casSharpness", d.casSharpness);
    d.targetFps = j.value("targetFps", d.targetFps);
    d.playbackSpeed = j.value("playbackSpeed", d.playbackSpeed);
    d.vsync = j.value("vsync", d.vsync);
    d.hdr10Bit = j.value("hdr10Bit", d.hdr10Bit);
}

static json VisualsToJson(const VisualSettings& v) {
    return {
        {"brightness", v.brightness},
        {"contrast", v.contrast},
        {"saturation", v.saturation},
        {"temperature", v.temperature},
        {"tint", v.tint},
        {"hueShift", v.hueShift},
        {"vignette", v.vignette},
        {"fitMode", (int)v.fitMode},
        {"zoom", v.zoom},
        {"panX", v.panX},
        {"panY", v.panY},
        {"autoDimNight", v.autoDimNight},
        {"autoDimDarkTheme", v.autoDimDarkTheme},
        {"nightDimAmount", v.nightDimAmount},
        {"readabilityZone", v.readabilityZone},
        {"readabilityStrength", v.readabilityStrength},
        {"parallaxEnabled", v.parallaxEnabled},
        {"parallaxStrength", v.parallaxStrength},
        {"clockOverlay", v.clockOverlay},
        {"clockOpacity", v.clockOpacity},
        {"audioReactive", v.audioReactive},
        {"audioReactiveIntensity", v.audioReactiveIntensity}
    };
}

static void VisualsFromJson(const json& j, VisualSettings& v) {
    v.brightness = j.value("brightness", v.brightness);
    v.contrast = j.value("contrast", v.contrast);
    v.saturation = j.value("saturation", v.saturation);
    v.temperature = j.value("temperature", v.temperature);
    v.tint = j.value("tint", v.tint);
    v.hueShift = j.value("hueShift", v.hueShift);
    v.vignette = j.value("vignette", v.vignette);
    v.fitMode = (FitMode)j.value("fitMode", (int)v.fitMode);
    v.zoom = j.value("zoom", v.zoom);
    v.panX = j.value("panX", v.panX);
    v.panY = j.value("panY", v.panY);
    v.autoDimNight = j.value("autoDimNight", v.autoDimNight);
    v.autoDimDarkTheme = j.value("autoDimDarkTheme", v.autoDimDarkTheme);
    v.nightDimAmount = j.value("nightDimAmount", v.nightDimAmount);
    v.readabilityZone = j.value("readabilityZone", v.readabilityZone);
    v.readabilityStrength = j.value("readabilityStrength", v.readabilityStrength);
    v.parallaxEnabled = j.value("parallaxEnabled", v.parallaxEnabled);
    v.parallaxStrength = j.value("parallaxStrength", v.parallaxStrength);
    v.clockOverlay = j.value("clockOverlay", v.clockOverlay);
    v.clockOpacity = j.value("clockOpacity", v.clockOpacity);
    v.audioReactive = j.value("audioReactive", v.audioReactive);
    v.audioReactiveIntensity = j.value("audioReactiveIntensity", v.audioReactiveIntensity);
}

static json WallpaperToJson(const WallpaperItem& w) {
    return {
        {"id", w.id},
        {"path", w.path},
        {"title", w.title},
        {"tags", w.tags},
        {"favorite", w.favorite},
        {"trimStartMs", w.trimStartMs},
        {"trimEndMs", w.trimEndMs},
        {"loopMode", (int)w.loopMode},
        {"volume", w.volume},
        {"visuals", VisualsToJson(w.visuals)},
        {"display", DisplayToJson(w.display)},
        {"width", w.width},
        {"height", w.height},
        {"fps", w.fps},
        {"bitrateKbps", w.bitrateKbps},
        {"codec", w.codec},
        {"builtinSceneIndex", w.builtinSceneIndex}
    };
}

static void WallpaperFromJson(const json& j, WallpaperItem& w) {
    w.id = j.value("id", w.id);
    w.path = j.value("path", w.path);
    w.title = j.value("title", w.title);
    if (j.contains("tags") && j["tags"].is_array()) {
        w.tags = j["tags"].get<std::vector<std::string>>();
    }
    w.favorite = j.value("favorite", w.favorite);
    w.trimStartMs = j.value("trimStartMs", w.trimStartMs);
    w.trimEndMs = j.value("trimEndMs", w.trimEndMs);
    w.loopMode = (LoopMode)j.value("loopMode", (int)w.loopMode);
    w.volume = j.value("volume", w.volume);
    if (j.contains("visuals") && j["visuals"].is_object()) VisualsFromJson(j["visuals"], w.visuals);
    if (j.contains("display") && j["display"].is_object()) DisplayFromJson(j["display"], w.display);
    w.width = j.value("width", w.width);
    w.height = j.value("height", w.height);
    w.fps = j.value("fps", w.fps);
    w.bitrateKbps = j.value("bitrateKbps", w.bitrateKbps);
    w.codec = j.value("codec", w.codec);
    w.builtinSceneIndex = j.value("builtinSceneIndex", w.builtinSceneIndex);
    if (w.id.empty() && !w.path.empty()) w.id = MakeWallpaperId(w.path);
}

void SeedBuiltinWallpapers(DSRConfig& cfg) {
    for (const auto& s : kBuiltinScenes) {
        bool exists = false;
        for (const auto& existing : cfg.library) {
            if (existing.id == s.id) {
                exists = true;
                break;
            }
        }
        if (exists) continue;

        WallpaperItem item;
        item.id = s.id;
        item.path = std::string("builtin://") + s.id;
        item.title = s.title;
        item.tags = { s.category, "4K" };
        item.width = 3840;
        item.height = 2160;
        item.fps = 30;
        item.codec = "GPU Shader";
        item.builtinSceneIndex = s.sceneIndex;
        cfg.library.push_back(std::move(item));
    }
    if (cfg.activeWallpaperId.empty() && !cfg.library.empty()) {
        cfg.activeWallpaperId = cfg.library[0].id;
    }
}

bool LoadConfig(DSRConfig& cfg) {
    bool portable = false;
    std::wstring path = GetConfigFilePath();
    ResolveDataDirectory(&portable);
    cfg.portableMode = portable;

    std::ifstream ifs{ fs::path(path) };
    if (!ifs.is_open()) {
        SeedBuiltinWallpapers(cfg);
        SaveConfig(cfg);
        return false;
    }

    try {
        json j;
        ifs >> j;
        cfg.multiMonitorMode = (MultiMonitorMode)j.value("multiMonitorMode", (int)cfg.multiMonitorMode);
        cfg.activeWallpaperId = j.value("activeWallpaperId", cfg.activeWallpaperId);
        cfg.startWithWindows = j.value("startWithWindows", cfg.startWithWindows);
        cfg.frame1StaticSync = j.value("frame1StaticSync", cfg.frame1StaticSync);

        cfg.hotkeyNext = j.value("hotkeyNext", cfg.hotkeyNext);
        cfg.hotkeyMute = j.value("hotkeyMute", cfg.hotkeyMute);
        cfg.hotkeyBoost = j.value("hotkeyBoost", cfg.hotkeyBoost);
        cfg.hotkeyStudio = j.value("hotkeyStudio", cfg.hotkeyStudio);

        if (j.contains("power") && j["power"].is_object()) {
            const auto& p = j["power"];
            cfg.power.alwaysOnDefault = p.value("alwaysOnDefault", cfg.power.alwaysOnDefault);
            cfg.power.pauseWhenGameRunning = p.value("pauseWhenGameRunning", cfg.power.pauseWhenGameRunning);
            cfg.power.pauseOnFullscreen = p.value("pauseOnFullscreen", cfg.power.pauseOnFullscreen);
            cfg.power.pauseOnMaximized = p.value("pauseOnMaximized", cfg.power.pauseOnMaximized);
            if (p.contains("occlusionWhitelist") && p["occlusionWhitelist"].is_array())
                cfg.power.occlusionWhitelist = p["occlusionWhitelist"].get<std::vector<std::string>>();
            cfg.power.performanceBoost = p.value("performanceBoost", cfg.power.performanceBoost);
            cfg.power.boostFpsCap = p.value("boostFpsCap", cfg.power.boostFpsCap);
            cfg.power.autoBatteryProfile = p.value("autoBatteryProfile", cfg.power.autoBatteryProfile);
            cfg.power.batteryFpsCap = p.value("batteryFpsCap", cfg.power.batteryFpsCap);
            cfg.power.batteryRenderScale = p.value("batteryRenderScale", cfg.power.batteryRenderScale);
            cfg.power.batteryBrightnessOffset = p.value("batteryBrightnessOffset", cfg.power.batteryBrightnessOffset);
            cfg.power.lowBatteryThreshold = p.value("lowBatteryThreshold", cfg.power.lowBatteryThreshold);
            cfg.power.lowBatteryFpsCap = p.value("lowBatteryFpsCap", cfg.power.lowBatteryFpsCap);
            cfg.power.pauseBelowLowBattery = p.value("pauseBelowLowBattery", cfg.power.pauseBelowLowBattery);
            cfg.power.pauseOnEnergySaver = p.value("pauseOnEnergySaver", cfg.power.pauseOnEnergySaver);
        }

        if (j.contains("audio") && j["audio"].is_object()) {
            const auto& a = j["audio"];
            cfg.audio.mutedByDefault = a.value("mutedByDefault", cfg.audio.mutedByDefault);
            cfg.audio.masterVolume = a.value("masterVolume", cfg.audio.masterVolume);
            cfg.audio.autoDuckOnOtherAudio = a.value("autoDuckOnOtherAudio", cfg.audio.autoDuckOnOtherAudio);
            cfg.audio.fadeTransitions = a.value("fadeTransitions", cfg.audio.fadeTransitions);
        }

        if (j.contains("automation") && j["automation"].is_object()) {
            const auto& au = j["automation"];
            cfg.automation.playlistEnabled = au.value("playlistEnabled", cfg.automation.playlistEnabled);
            cfg.automation.shuffle = au.value("shuffle", cfg.automation.shuffle);
            cfg.automation.cycleIntervalMinutes = au.value("cycleIntervalMinutes", cfg.automation.cycleIntervalMinutes);
            cfg.automation.cycleOnStartup = au.value("cycleOnStartup", cfg.automation.cycleOnStartup);
            cfg.automation.dayNightSchedule = au.value("dayNightSchedule", cfg.automation.dayNightSchedule);
            cfg.automation.dayStartHour = au.value("dayStartHour", cfg.automation.dayStartHour);
            cfg.automation.nightStartHour = au.value("nightStartHour", cfg.automation.nightStartHour);
            cfg.automation.dayWallpaperId = au.value("dayWallpaperId", cfg.automation.dayWallpaperId);
            cfg.automation.nightWallpaperId = au.value("nightWallpaperId", cfg.automation.nightWallpaperId);
            cfg.automation.syncWithWindowsTheme = au.value("syncWithWindowsTheme", cfg.automation.syncWithWindowsTheme);
            cfg.automation.lightThemeWallpaperId = au.value("lightThemeWallpaperId", cfg.automation.lightThemeWallpaperId);
            cfg.automation.darkThemeWallpaperId = au.value("darkThemeWallpaperId", cfg.automation.darkThemeWallpaperId);
            cfg.automation.ffmpegPath = au.value("ffmpegPath", cfg.automation.ffmpegPath);
        }

        cfg.monitorBindings.clear();
        if (j.contains("monitorBindings") && j["monitorBindings"].is_array()) {
            for (const auto& mb : j["monitorBindings"]) {
                MonitorBinding b;
                b.monitorIndex = mb.value("monitorIndex", 0u);
                b.wallpaperId = mb.value("wallpaperId", "");
                b.bezelCompensationPx = mb.value("bezelCompensationPx", 0.0f);
                cfg.monitorBindings.push_back(std::move(b));
            }
        }

        cfg.library.clear();
        if (j.contains("library") && j["library"].is_array()) {
            for (const auto& item : j["library"]) {
                WallpaperItem w;
                WallpaperFromJson(item, w);
                cfg.library.push_back(std::move(w));
            }
        }
        bool hasBuiltins = false;
        for (const auto& w : cfg.library) {
            if (w.builtinSceneIndex >= 0) { hasBuiltins = true; break; }
        }
        if (!hasBuiltins) {
            SeedBuiltinWallpapers(cfg);
            SaveConfig(cfg);
        }
        return true;
    } catch (...) {
        return false;
    }
}

bool SaveConfig(const DSRConfig& cfg) {
    json j;
    j["multiMonitorMode"] = (int)cfg.multiMonitorMode;
    j["activeWallpaperId"] = cfg.activeWallpaperId;
    j["startWithWindows"] = cfg.startWithWindows;
    j["frame1StaticSync"] = cfg.frame1StaticSync;
    j["hotkeyNext"] = cfg.hotkeyNext;
    j["hotkeyMute"] = cfg.hotkeyMute;
    j["hotkeyBoost"] = cfg.hotkeyBoost;
    j["hotkeyStudio"] = cfg.hotkeyStudio;

    j["power"] = {
        {"alwaysOnDefault", cfg.power.alwaysOnDefault},
        {"pauseWhenGameRunning", cfg.power.pauseWhenGameRunning},
        {"pauseOnFullscreen", cfg.power.pauseOnFullscreen},
        {"pauseOnMaximized", cfg.power.pauseOnMaximized},
        {"occlusionWhitelist", cfg.power.occlusionWhitelist},
        {"performanceBoost", cfg.power.performanceBoost},
        {"boostFpsCap", cfg.power.boostFpsCap},
        {"autoBatteryProfile", cfg.power.autoBatteryProfile},
        {"batteryFpsCap", cfg.power.batteryFpsCap},
        {"batteryRenderScale", cfg.power.batteryRenderScale},
        {"batteryBrightnessOffset", cfg.power.batteryBrightnessOffset},
        {"lowBatteryThreshold", cfg.power.lowBatteryThreshold},
        {"lowBatteryFpsCap", cfg.power.lowBatteryFpsCap},
        {"pauseBelowLowBattery", cfg.power.pauseBelowLowBattery},
        {"pauseOnEnergySaver", cfg.power.pauseOnEnergySaver}
    };

    j["audio"] = {
        {"mutedByDefault", cfg.audio.mutedByDefault},
        {"masterVolume", cfg.audio.masterVolume},
        {"autoDuckOnOtherAudio", cfg.audio.autoDuckOnOtherAudio},
        {"fadeTransitions", cfg.audio.fadeTransitions}
    };

    j["automation"] = {
        {"playlistEnabled", cfg.automation.playlistEnabled},
        {"shuffle", cfg.automation.shuffle},
        {"cycleIntervalMinutes", cfg.automation.cycleIntervalMinutes},
        {"cycleOnStartup", cfg.automation.cycleOnStartup},
        {"dayNightSchedule", cfg.automation.dayNightSchedule},
        {"dayStartHour", cfg.automation.dayStartHour},
        {"nightStartHour", cfg.automation.nightStartHour},
        {"dayWallpaperId", cfg.automation.dayWallpaperId},
        {"nightWallpaperId", cfg.automation.nightWallpaperId},
        {"syncWithWindowsTheme", cfg.automation.syncWithWindowsTheme},
        {"lightThemeWallpaperId", cfg.automation.lightThemeWallpaperId},
        {"darkThemeWallpaperId", cfg.automation.darkThemeWallpaperId},
        {"ffmpegPath", cfg.automation.ffmpegPath}
    };

    j["monitorBindings"] = json::array();
    for (const auto& mb : cfg.monitorBindings) {
        j["monitorBindings"].push_back({
            {"monitorIndex", mb.monitorIndex},
            {"wallpaperId", mb.wallpaperId},
            {"bezelCompensationPx", mb.bezelCompensationPx}
        });
    }

    j["library"] = json::array();
    for (const auto& w : cfg.library) {
        j["library"].push_back(WallpaperToJson(w));
    }

    std::wstring path = GetConfigFilePath();
    std::wstring tmpPath = path + L".tmp";
    {
        std::ofstream ofs{ fs::path(tmpPath), std::ios::trunc };
        if (!ofs.is_open()) return false;
        ofs << j.dump(2);
    }
    return MoveFileExW(tmpPath.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}

bool ExportDSRPack(const std::wstring& filePath, const WallpaperItem& item) {
    json pack;
    pack["dsrpackVersion"] = 1;
    pack["preset"] = WallpaperToJson(item);
    std::ofstream ofs{ fs::path(filePath), std::ios::trunc };
    if (!ofs.is_open()) return false;
    ofs << pack.dump(2);
    return true;
}

bool ImportDSRPack(const std::wstring& filePath, WallpaperItem& outItem) {
    std::ifstream ifs{ fs::path(filePath) };
    if (!ifs.is_open()) return false;
    try {
        json pack;
        ifs >> pack;
        if (pack.contains("preset") && pack["preset"].is_object()) {
            WallpaperFromJson(pack["preset"], outItem);
            return true;
        }
        return false;
    } catch (...) {
        return false;
    }
}

} // namespace dsr

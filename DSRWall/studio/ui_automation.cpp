#include "glass_theme.hpp"
#include <commdlg.h>
#include <filesystem>
#include <thread>

namespace fs = std::filesystem;

namespace dsr {

static void LaunchExternalFFmpegOptimize(StudioState& st, const std::wstring& inputPath) {
    auto job = st.ffmpegJob;
    if (!job || job->running.load() || inputPath.empty()) return;
    std::wstring ffmpeg = Utf8ToWide(st.config.automation.ffmpegPath);
    if (ffmpeg.empty()) ffmpeg = L"ffmpeg.exe";

    fs::path inP(inputPath);
    fs::path outP = inP.parent_path() / (inP.stem().wstring() + L"_dsr_opt.mp4");
    std::wstring cmd = L"\"" + ffmpeg + L"\" -y -i \"" + inputPath +
        L"\" -c:v libx264 -profile:v high -level:v 4.2 -pix_fmt nv12 -crf 19 -preset fast -refs 3 -movflags +faststart \"" +
        outP.wstring() + L"\"";

    job->running.store(true);
    {
        std::lock_guard<std::mutex> lk(job->mtx);
        job->text = "Optimizing with external ffmpeg.exe...";
    }

    std::thread([job, cmd, outP]() {
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        std::wstring mutableCmd = cmd;
        std::string resultMsg;
        if (CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
            WaitForSingleObject(pi.hProcess, INFINITE);
            DWORD code = 1;
            GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            resultMsg = (code == 0) ? ("Optimized: " + WideToUtf8(outP.filename().wstring())) : "FFmpeg failed (check path/codecs)";
        } else {
            resultMsg = "Could not launch ffmpeg.exe (set path in Settings)";
        }
        {
            std::lock_guard<std::mutex> lk(job->mtx);
            job->text = resultMsg;
        }
        job->running.store(false);
    }).detach();
}

void RenderAutomationTab(StudioState& st) {
    bool changed = false;
    float halfW = (ImGui::GetContentRegionAvail().x - 16.0f) * 0.5f;

    if (theme::BeginGlassCard("##power_card", "Power, Battery & Always-On Rules", ImVec2(halfW, 310.0f))) {
        auto& p = st.config.power;
        changed |= theme::GlassToggle("Always-On (No-Pause) Default", &p.alwaysOnDefault,
            "Keeps wallpaper running smoothly at all times even when apps are maximized.");
        if (!p.alwaysOnDefault) {
            changed |= theme::GlassToggle("Pause on Fullscreen App (Opt-In)", &p.pauseOnFullscreen);
            changed |= theme::GlassToggle("Pause on Maximized App (Opt-In)", &p.pauseOnMaximized);
        }

        changed |= theme::GlassToggle("Performance Boost Mode (Gaming)", &p.performanceBoost);
        int boostFps = static_cast<int>(p.boostFpsCap);
        if (ImGui::SliderInt("Boost Mode FPS Cap", &boostFps, 10, 60)) {
            p.boostFpsCap = static_cast<uint32_t>(boostFps);
            changed = true;
        }

        changed |= theme::GlassToggle("Auto AC / Battery Profile", &p.autoBatteryProfile);
        int batFps = static_cast<int>(p.batteryFpsCap);
        if (ImGui::SliderInt("Battery FPS Cap", &batFps, 15, 60)) {
            p.batteryFpsCap = static_cast<uint32_t>(batFps);
            changed = true;
        }
        changed |= ImGui::SliderFloat("Battery Render Scale", &p.batteryRenderScale, 0.50f, 1.00f, "%.2fx");

        int lowThresh = static_cast<int>(p.lowBatteryThreshold);
        if (ImGui::SliderInt("Low Battery Threshold (%)", &lowThresh, 5, 40)) {
            p.lowBatteryThreshold = static_cast<uint32_t>(lowThresh);
            changed = true;
        }
        changed |= theme::GlassToggle("Pause Below Low Battery", &p.pauseBelowLowBattery);
        ImGui::SameLine();
        changed |= theme::GlassToggle("Pause on Energy Saver", &p.pauseOnEnergySaver);
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, 16.0f);

    if (theme::BeginGlassCard("##sched_card", "Playlists, Day/Night & Theme Scheduler", ImVec2(halfW, 310.0f))) {
        auto& au = st.config.automation;
        changed |= theme::GlassToggle("Enable Smart Playlist Cycling", &au.playlistEnabled);
        changed |= theme::GlassToggle("Non-Repeating Shuffle", &au.shuffle);
        ImGui::SameLine();
        changed |= theme::GlassToggle("Cycle on Startup", &au.cycleOnStartup);
        int mins = static_cast<int>(au.cycleIntervalMinutes);
        if (ImGui::SliderInt("Cycle Interval (min)", &mins, 1, 180)) {
            au.cycleIntervalMinutes = static_cast<uint32_t>(mins);
            changed = true;
        }

        ImGui::Separator();
        changed |= theme::GlassToggle("Day / Night Time Schedule", &au.dayNightSchedule);
        if (au.dayNightSchedule) {
            changed |= ImGui::SliderInt("Day Start Hour", &au.dayStartHour, 4, 12);
            changed |= ImGui::SliderInt("Night Start Hour", &au.nightStartHour, 16, 23);
        }
        changed |= theme::GlassToggle("Sync with Windows Light / Dark Theme", &au.syncWithWindowsTheme);

        ImGui::Separator();
        const char* mmModes[] = { "Single-Decode Mirror (Lowest RAM)", "Per-Monitor Independent", "Ultrawide Spanned" };
        int mm = static_cast<int>(st.config.multiMonitorMode);
        if (ImGui::Combo("Multi-Monitor Mode", &mm, mmModes, IM_ARRAYSIZE(mmModes))) {
            st.config.multiMonitorMode = static_cast<MultiMonitorMode>(mm);
            changed = true;
        }
    }
    theme::EndGlassCard();

    ImGui::Spacing();

    if (theme::BeginGlassCard("##ffmpeg_card", "One-Click External FFmpeg Video Optimizer (Studio-Only)", ImVec2(0, 120.0f))) {
        char ffBuf[260]{};
        strncpy_s(ffBuf, st.config.automation.ffmpegPath.c_str(), _TRUNCATE);
        ImGui::SetNextItemWidth(360.0f);
        if (ImGui::InputTextWithHint("##ffmpeg_path", "Path to external ffmpeg.exe (optional, auto-PATH)", ffBuf, sizeof(ffBuf))) {
            st.config.automation.ffmpegPath = ffBuf;
            SaveConfig(st.config);
        }
        ImGui::SameLine();
        WallpaperItem* active = st.GetActiveWallpaper();
        bool busy = st.ffmpegJob && st.ffmpegJob->running.load();
        if (theme::GlassButton("Optimize Active Clip (NV12 H.264)", ImVec2(240, 30), true) && active && !busy) {
            LaunchExternalFFmpegOptimize(st, Utf8ToWide(active->path));
        }
        ImGui::SameLine();
        std::string statusText = "Idle";
        if (st.ffmpegJob) {
            std::lock_guard<std::mutex> lk(st.ffmpegJob->mtx);
            statusText = st.ffmpegJob->text;
        }
        ImGui::TextColored(ImVec4(0.76f, 0.70f, 0.92f, 1.0f), "%s", statusText.c_str());
    }
    theme::EndGlassCard();

    if (changed) {
        st.ApplyAndSync();
    }
}

void RenderSettingsTab(StudioState& st) {
    RenderTelemetryTab(st);
    ImGui::Spacing();

    const float uiScale = (std::max)(1.0f, ImGui::GetFontSize() / 16.5f);
    bool changed = false;
    float colGap = 16.0f * uiScale;
    float halfW = (ImGui::GetContentRegionAvail().x - colGap) * 0.5f;
    float settingsCardH = 315.0f * uiScale;

    if (theme::BeginGlassCard("##audio_settings", "Windows Integration & Color Tone", ImVec2(halfW, settingsCardH))) {
        if (theme::GlassToggle("Start DSRWall with Windows (Tray Engine)", &st.config.startWithWindows)) {
            HKEY hKey = nullptr;
            if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
                RegDeleteValueW(hKey, L"DSRWallDaemon");
                if (st.config.startWithWindows) {
                    std::wstring exeCmd = L"\"" + (fs::path(GetExeDirectory()) / L"DSRWall.exe").wstring() + L"\" --engine";
                    RegSetValueExW(hKey, L"DSRWall", 0, REG_SZ,
                        reinterpret_cast<const BYTE*>(exeCmd.c_str()), static_cast<DWORD>((exeCmd.size() + 1) * sizeof(wchar_t)));
                } else {
                    RegDeleteValueW(hKey, L"DSRWall");
                }
                RegCloseKey(hKey);
            }
            changed = true;
        }
        changed |= theme::GlassToggle("Muted by Default (Recommended)", &st.config.audio.mutedByDefault);
        changed |= ImGui::SliderFloat("Master Volume", &st.config.audio.masterVolume, 0.0f, 1.0f, "%.0f%%");
        changed |= theme::GlassToggle("Auto-Duck When Other Apps Play Audio", &st.config.audio.autoDuckOnOtherAudio);

        if (WallpaperItem* item = st.GetActiveWallpaper()) {
            ImGui::Separator();
            changed |= ImGui::SliderFloat("Brightness", &item->visuals.brightness, -0.50f, 0.50f, "%.2f");
            changed |= ImGui::SliderFloat("Contrast", &item->visuals.contrast, 0.50f, 2.00f, "%.2f");
            changed |= ImGui::SliderFloat("Saturation", &item->visuals.saturation, 0.00f, 2.00f, "%.2f");
        }
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, colGap);

    if (theme::BeginGlassCard("##hotkeys_settings", "Global Hotkeys, CLI & Presets", ImVec2(halfW, settingsCardH))) {
        auto editHk = [&](const char* label, std::string& val) {
            char buf[64]{};
            strncpy_s(buf, val.c_str(), _TRUNCATE);
            if (ImGui::InputText(label, buf, sizeof(buf))) {
                val = buf;
                changed = true;
            }
        };
        editHk("Next Wallpaper", st.config.hotkeyNext);
        editHk("Mute / Unmute", st.config.hotkeyMute);
        editHk("Eco Cool Mode", st.config.hotkeyBoost);
        editHk("Open Studio", st.config.hotkeyStudio);

        ImGui::Spacing();
        ImGui::Text("Portable Mode: %s", st.config.portableMode ? "ACTIVE (portable.flag)" : "Standard (%LOCALAPPDATA%\\DSRWall)");
        ImGui::TextWrapped("CLI: DSRWall.exe --set \"clip.mp4\" --res 3840x2160 --fps 30 --profile boost");
        ImGui::Spacing();
        if (theme::GlassButton("Close Studio -> Tray (<20 MB)", ImVec2(248.0f * uiScale, 32.0f * uiScale), true)) {
            if (st.hwnd) PostMessageW(st.hwnd, WM_CLOSE, 0, 0);
        }
    }
    theme::EndGlassCard();

    if (changed) {
        st.ApplyAndSync();
    }
}

} // namespace dsr

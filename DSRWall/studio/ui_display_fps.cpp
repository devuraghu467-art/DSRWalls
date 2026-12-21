#include "glass_theme.hpp"
#include <algorithm>
#include <cstdio>

namespace dsr {

void RenderDisplayFpsTab(StudioState& st) {
    WallpaperItem* item = st.GetActiveWallpaper();
    if (!item) {
        if (theme::BeginGlassCard("##no_wp_disp", "Playback & Cooling", ImVec2(0, 140))) {
            ImGui::TextWrapped("Select a wallpaper in the Wallpapers tab to configure FPS, resolution, and cooling.");
        }
        theme::EndGlassCard();
        return;
    }

    auto& d = item->display;
    auto& p = st.config.power;
    bool changed = false;

    const float uiScale = (std::max)(1.0f, ImGui::GetFontSize() / 16.5f);
    float availW = ImGui::GetContentRegionAvail().x;
    float kpiGap = 12.0f * uiScale;
    float kpiW = (availW - kpiGap * 3.0f) * 0.25f;

    // Top 4 KPI Glass Summary Cards (matching PlaybackPanel.tsx)
    auto drawKpi = [&](const char* id, const char* label, const char* value, const char* sub, ImVec4 valCol) {
        if (theme::BeginGlassCard(id, nullptr, ImVec2(kpiW, 102.0f * uiScale))) {
            ImGui::TextColored(ImVec4(0.75f, 0.69f, 0.88f, 0.85f), "%s", label);
            ImGui::SetWindowFontScale(1.24f);
            ImGui::TextColored(valCol, "%s", value);
            ImGui::SetWindowFontScale(1.0f);
            ImGui::TextColored(ImVec4(0.70f, 0.65f, 0.82f, 0.72f), "%s", sub);
        }
        theme::EndGlassCard();
    };

    char ramVal[32]{};
    snprintf(ramVal, sizeof(ramVal), "%.1f MB", st.telemetry.daemonPrivateRamMB);
    drawKpi("##kpi_ram", "Engine RAM", ramVal, "Strict < 20 MB Target",
        st.telemetry.daemonPrivateRamMB < 20.0 ? ImVec4(0.20f, 0.86f, 0.60f, 1.0f) : ImVec4(0.96f, 0.72f, 0.25f, 1.0f));
    ImGui::SameLine(0.0f, kpiGap);

    drawKpi("##kpi_therm", "Thermal Load",
        p.performanceBoost ? "Low (Eco)" : "Balanced",
        p.performanceBoost ? "Eco Cool 30 FPS Cap" : "GPU Hardware Pacing",
        ImVec4(0.78f, 0.64f, 1.0f, 1.0f));
    ImGui::SameLine(0.0f, kpiGap);

    drawKpi("##kpi_bat", "Battery Impact",
        p.pauseWhenGameRunning ? "Game Guard On" : "Minimal",
        st.telemetry.gamePaused ? "Stopped (Game Active)" : "Waitable VBlank Timer",
        ImVec4(0.95f, 0.93f, 1.0f, 1.0f));
    ImGui::SameLine(0.0f, kpiGap);

    drawKpi("##kpi_ssd", "SSD Writes", "0 / min", "No disk thumbnail cache",
        ImVec4(0.20f, 0.86f, 0.60f, 1.0f));

    ImGui::Spacing();
    ImGui::Spacing();

    float colGap = 16.0f * uiScale;
    float halfW = (availW - colGap) * 0.5f;
    float panelH = 440.0f * uiScale;

    if (theme::BeginGlassCard("##res_card", "Playback, Resolution & GPU Scaling", ImVec2(halfW, panelH))) {
        ImGui::TextColored(ImVec4(0.75f, 0.68f, 0.90f, 1.0f), "Target Framerate (FPS)");
        struct FpsPreset { const char* label; uint32_t fps; };
        const FpsPreset fpsPresets[] = {
            {"24 FPS", 24}, {"30 FPS", 30}, {"60 FPS", 60}, {"120 FPS", 120}, {"Native", 0}
        };
        float fpsBtnW = (ImGui::GetContentRegionAvail().x - 32.0f * uiScale) / 5.0f;
        for (int i = 0; i < IM_ARRAYSIZE(fpsPresets); ++i) {
            if (i > 0) ImGui::SameLine(0.0f, 8.0f * uiScale);
            bool active = (d.targetFps == fpsPresets[i].fps);
            if (theme::GlassButton(fpsPresets[i].label, ImVec2(fpsBtnW, 32.0f * uiScale), active)) {
                d.targetFps = fpsPresets[i].fps;
                changed = true;
            }
        }

        ImGui::Spacing();
        const char* presets[] = {
            "Native Monitor Max (Recommended)",
            "4K UHD (3840x2160)",
            "1440p QHD (2560x1440)",
            "1080p FHD (1920x1080)",
            "720p HD (1280x720)",
            "Custom Width x Height"
        };
        int curPreset = static_cast<int>(d.resPreset);
        if (ImGui::Combo("Resolution Preset", &curPreset, presets, IM_ARRAYSIZE(presets))) {
            d.resPreset = static_cast<ResolutionPreset>(curPreset);
            changed = true;
        }

        if (d.resPreset == ResolutionPreset::Custom) {
            int cw = static_cast<int>(d.customWidth);
            int ch = static_cast<int>(d.customHeight);
            if (ImGui::InputInt("Custom Width", &cw, 16, 128)) {
                d.customWidth = static_cast<uint32_t>(std::clamp(cw, 640, 7680));
                changed = true;
            }
            if (ImGui::InputInt("Custom Height", &ch, 16, 128)) {
                d.customHeight = static_cast<uint32_t>(std::clamp(ch, 360, 4320));
                changed = true;
            }
        }

        ImGui::Spacing();
        changed |= ImGui::SliderFloat("Render Scale", &d.renderScale, 0.50f, 1.50f, "%.2fx");

        const char* filters[] = { "Bilinear (Coolest / Lowest Power)", "Bicubic (Catmull-Rom)", "Lanczos 2-Lobe (Razor Sharp)" };
        int curFilter = static_cast<int>(d.scaleFilter);
        if (ImGui::Combo("GPU Scaling Filter", &curFilter, filters, IM_ARRAYSIZE(filters))) {
            d.scaleFilter = static_cast<ScaleFilter>(curFilter);
            changed = true;
        }

        changed |= ImGui::SliderFloat("CAS Sharpness", &d.casSharpness, 0.0f, 1.0f, "%.0f%%");
        changed |= ImGui::SliderFloat("Playback Speed", &d.playbackSpeed, 0.25f, 2.00f, "%.2fx");
        changed |= theme::GlassToggle("Flip-Model VSync (Zero Busy-Wait)", &d.vsync);
        changed |= theme::GlassToggle("10-Bit / HDR Passthrough", &d.hdr10Bit);
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, colGap);

    if (theme::BeginGlassCard("##cooling_card", "Cooling, Battery & Game Guard Rules", ImVec2(halfW, panelH))) {
        changed |= theme::GlassToggle("Continuous Always-On Play", &p.alwaysOnDefault,
            "Never pauses when regular desktop windows or browsers are maximized.");
        changed |= theme::GlassToggle("Stop Wallpaper When Game Is Running", &p.pauseWhenGameRunning,
            "Automatically stops decoding & rendering while exclusive or borderless fullscreen games run.");
        changed |= theme::GlassToggle("Eco Cool Mode (30 FPS Cap / Low Heat)", &p.performanceBoost,
            "Caps FPS to 30 and lowers process priority for cooler laptop thermals.");
        changed |= theme::GlassToggle("Auto Battery Saver on Unplug", &p.autoBatteryProfile,
            "Applies gentler render scale & 30 FPS cap automatically on battery.");
        changed |= theme::GlassToggle("Muted by Default (Zero Audio Overhead)", &st.config.audio.mutedByDefault);

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const char* mmModes[] = { "Mirror Single Decode (Lowest RAM)", "Per-Monitor Independent", "Ultrawide Spanned" };
        int mm = static_cast<int>(st.config.multiMonitorMode);
        if (ImGui::Combo("Multi-Monitor Mode", &mm, mmModes, IM_ARRAYSIZE(mmModes))) {
            st.config.multiMonitorMode = static_cast<MultiMonitorMode>(mm);
            changed = true;
        }

        ImGui::Spacing();
        if (!st.monitors.empty()) {
            ImGui::TextColored(ImVec4(0.85f, 0.72f, 1.0f, 1.0f), "Detected Physical Displays");
            for (const auto& m : st.monitors) {
                ImGui::BulletText("%s", m.name.c_str());
            }
        }
    }
    theme::EndGlassCard();

    if (changed) {
        st.ApplyAndSync();
    }
}

} // namespace dsr

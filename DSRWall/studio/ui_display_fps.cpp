#include "glass_theme.hpp"
#include <algorithm>

namespace dsr {

void RenderDisplayFpsTab(StudioState& st) {
    WallpaperItem* item = st.GetActiveWallpaper();
    if (!item) {
        if (theme::BeginGlassCard("##no_wp_disp", "Display & FPS Controls", ImVec2(0, 140))) {
            ImGui::TextWrapped("Select or add a wallpaper in Library first to customize resolution, scaling filters, and FPS pacing.");
        }
        theme::EndGlassCard();
        return;
    }

    auto& d = item->display;
    bool changed = false;

    float halfW = (ImGui::GetContentRegionAvail().x - 16.0f) * 0.5f;

    if (theme::BeginGlassCard("##res_card", "Output Resolution & Sharpness", ImVec2(halfW, 410.0f))) {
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
        if (ImGui::IsItemHovered()) {
            ImGui::SetTooltip("50%-100% saves GPU power; 125%-150% enables crisp supersampling.");
        }

        const char* filters[] = { "Bilinear (Fastest)", "Bicubic (Catmull-Rom)", "Lanczos 2-Lobe (Razor Sharp)" };
        int curFilter = static_cast<int>(d.scaleFilter);
        if (ImGui::Combo("GPU Scaling Filter", &curFilter, filters, IM_ARRAYSIZE(filters))) {
            d.scaleFilter = static_cast<ScaleFilter>(curFilter);
            changed = true;
        }

        changed |= ImGui::SliderFloat("CAS Sharpness", &d.casSharpness, 0.0f, 1.0f, "%.0f%%");
        changed |= theme::GlassToggle("10-Bit / HDR Passthrough (R10G10B10A2)", &d.hdr10Bit, "Use 10-bit DXGI swapchain on HDR displays.");
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, 16.0f);

    if (theme::BeginGlassCard("##fps_card", "120 FPS Frame Pacing & Speed", ImVec2(halfW, 410.0f))) {
        ImGui::TextColored(ImVec4(0.75f, 0.68f, 0.90f, 1.0f), "FPS Presets");
        struct FpsPreset { const char* label; uint32_t fps; };
        const FpsPreset fpsPresets[] = {
            {"Native", 0}, {"120 FPS", 120}, {"90 FPS", 90}, {"60 FPS", 60},
            {"48 FPS", 48}, {"30 FPS", 30}, {"24 FPS", 24}
        };
        for (int i = 0; i < IM_ARRAYSIZE(fpsPresets); ++i) {
            if (i > 0 && i != 4) ImGui::SameLine();
            bool active = (d.targetFps == fpsPresets[i].fps);
            if (theme::GlassButton(fpsPresets[i].label, ImVec2(82, 32), active)) {
                d.targetFps = fpsPresets[i].fps;
                changed = true;
            }
        }

        ImGui::Spacing();
        int customFps = static_cast<int>(d.targetFps);
        if (ImGui::SliderInt("Custom Numeric FPS (0 = Native)", &customFps, 0, 240)) {
            d.targetFps = (customFps > 0 && customFps < 10) ? 10u : static_cast<uint32_t>(customFps);
            changed = true;
        }

        changed |= ImGui::SliderFloat("Playback Speed", &d.playbackSpeed, 0.25f, 2.00f, "%.2fx");
        changed |= theme::GlassToggle("Flip-Model VSync (Zero Busy-Wait)", &d.vsync, "Synchronizes to VBlank via high-res waitable objects.");
        changed |= theme::GlassToggle("Continuous Always-On Play", &st.config.power.alwaysOnDefault,
            "Keeps wallpaper running smoothly at all times without pausing when regular windows open.");
        changed |= theme::GlassToggle("Stop Wallpaper When Game Is Running", &st.config.power.pauseWhenGameRunning,
            "Automatically stops video decoding and rendering whenever a fullscreen or borderless game runs.");
        changed |= theme::GlassToggle("Eco Cool Mode (30 FPS / Low Heat)", &st.config.power.performanceBoost,
            "Caps framerate at 30 FPS for minimal battery drain, SSD hygiene, and cool laptop temps.");
        changed |= theme::GlassToggle("Auto Battery Cap on Unplug", &st.config.power.autoBatteryProfile);

        ImGui::Spacing();
        if (!st.monitors.empty()) {
            ImGui::Separator();
            ImGui::Spacing();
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

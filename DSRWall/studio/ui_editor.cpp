#include "glass_theme.hpp"
#include <commdlg.h>
#include <algorithm>
#include <cstdio>

namespace dsr {

static std::string FormatMs(uint64_t ms) {
    uint64_t secs = ms / 1000ULL;
    uint64_t mins = secs / 60ULL;
    secs %= 60ULL;
    uint64_t remMs = (ms % 1000ULL) / 10ULL;
    char buf[32];
    snprintf(buf, sizeof(buf), "%02llu:%02llu.%02llu",
        static_cast<unsigned long long>(mins),
        static_cast<unsigned long long>(secs),
        static_cast<unsigned long long>(remMs));
    return buf;
}

void RenderEditorTab(StudioState& st) {
    WallpaperItem* item = st.GetActiveWallpaper();
    if (!item) {
        if (theme::BeginGlassCard("##no_wp_edit", "Studio Editor", ImVec2(0, 140))) {
            ImGui::TextWrapped("Select a wallpaper in Library to edit color grading, framing, readability zones, and loop trim timestamps.");
        }
        theme::EndGlassCard();
        return;
    }

    auto& v = item->visuals;
    bool changed = false;
    float halfW = (ImGui::GetContentRegionAvail().x - 16.0f) * 0.5f;

    if (theme::BeginGlassCard("##color_grade", "Single-Pass HLSL Color Grading", ImVec2(halfW, 330.0f))) {
        changed |= ImGui::SliderFloat("Brightness", &v.brightness, -0.50f, 0.50f, "%.2f");
        changed |= ImGui::SliderFloat("Contrast", &v.contrast, 0.50f, 2.00f, "%.2f");
        changed |= ImGui::SliderFloat("Saturation", &v.saturation, 0.00f, 2.00f, "%.2f");
        changed |= ImGui::SliderFloat("Temperature", &v.temperature, -1.00f, 1.00f, "%.2f");
        changed |= ImGui::SliderFloat("Tint", &v.tint, -1.00f, 1.00f, "%.2f");
        changed |= ImGui::SliderFloat("Hue Shift (deg)", &v.hueShift, -180.0f, 180.0f, "%.0f");
        changed |= ImGui::SliderFloat("Edge Vignette", &v.vignette, 0.00f, 1.00f, "%.2f");

        if (theme::GlassButton("Reset Color Grade", ImVec2(150, 30), false)) {
            v.brightness = 0.0f; v.contrast = 1.0f; v.saturation = 1.0f;
            v.temperature = 0.0f; v.tint = 0.0f; v.hueShift = 0.0f; v.vignette = 0.12f;
            changed = true;
        }
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, 16.0f);

    if (theme::BeginGlassCard("##framing_fx", "Smart Framing & Opt-In Shaders", ImVec2(halfW, 330.0f))) {
        const char* fitModes[] = { "Cover (Fill)", "Contain (Letterbox)", "Stretch", "Tile" };
        int curFit = static_cast<int>(v.fitMode);
        if (ImGui::Combo("Fit Mode", &curFit, fitModes, IM_ARRAYSIZE(fitModes))) {
            v.fitMode = static_cast<FitMode>(curFit);
            changed = true;
        }
        changed |= ImGui::SliderFloat("Zoom", &v.zoom, 0.50f, 3.00f, "%.2fx");
        changed |= ImGui::SliderFloat("Pan X", &v.panX, -1.00f, 1.00f, "%.2f");
        changed |= ImGui::SliderFloat("Pan Y", &v.panY, -1.00f, 1.00f, "%.2f");

        ImGui::Separator();
        changed |= theme::GlassToggle("Icon & Taskbar Readability Zone", &v.readabilityZone);
        if (v.readabilityZone) {
            changed |= ImGui::SliderFloat("Readability Strength", &v.readabilityStrength, 0.0f, 1.0f, "%.2f");
        }
        changed |= theme::GlassToggle("Auto-Dim at Night", &v.autoDimNight);
        ImGui::SameLine();
        changed |= theme::GlassToggle("Dim on Dark Theme", &v.autoDimDarkTheme);
        if (v.autoDimNight || v.autoDimDarkTheme) {
            changed |= ImGui::SliderFloat("Night Dim Amount", &v.nightDimAmount, 0.05f, 0.65f, "%.2f");
        }
        changed |= theme::GlassToggle("Parallax Mouse Shift (Opt-In)", &v.parallaxEnabled);
        ImGui::SameLine();
        changed |= theme::GlassToggle("Minimal Clock Overlay (Opt-In)", &v.clockOverlay);
        changed |= theme::GlassToggle("Audio-Reactive Purple Glow (Opt-In)", &v.audioReactive,
            "Uses WASAPI Loopback only when enabled; 0 KB overhead when disabled.");
        if (v.audioReactive) {
            changed |= ImGui::SliderFloat("Audio Glow Intensity", &v.audioReactiveIntensity, 0.05f, 1.0f, "%.2f");
        }
    }
    theme::EndGlassCard();

    ImGui::Spacing();

    if (theme::BeginGlassCard("##trimmer_card", "Non-Destructive Loop Trimmer & .dsrpack Presets", ImVec2(0, 175.0f))) {
        uint64_t totalMs = st.telemetry.durationMs > 0 ? st.telemetry.durationMs : 30000ULL;
        float startSec = static_cast<float>(item->trimStartMs) / 1000.0f;
        float endSec = static_cast<float>(item->trimEndMs > 0 ? item->trimEndMs : totalMs) / 1000.0f;
        float maxSec = static_cast<float>(totalMs) / 1000.0f;

        ImGui::Text("Clip Window: %s  ->  %s   (Live Pos: %s)",
            FormatMs(item->trimStartMs).c_str(),
            FormatMs(item->trimEndMs > 0 ? item->trimEndMs : totalMs).c_str(),
            FormatMs(st.telemetry.positionMs).c_str());

        if (ImGui::SliderFloat("Loop Start (s)", &startSec, 0.0f, (std::max)(0.5f, endSec - 0.5f), "%.2f s")) {
            item->trimStartMs = static_cast<uint64_t>(startSec * 1000.0f);
            changed = true;
        }
        if (ImGui::SliderFloat("Loop End (s)", &endSec, startSec + 0.5f, maxSec, "%.2f s")) {
            item->trimEndMs = static_cast<uint64_t>(endSec * 1000.0f);
            changed = true;
        }

        const char* loopModes[] = { "Seamless End->Start Loop", "Ping-Pong (Forward + Reverse)" };
        int curLoop = static_cast<int>(item->loopMode);
        ImGui::SetNextItemWidth(260.0f);
        if (ImGui::Combo("Loop Engine Mode", &curLoop, loopModes, IM_ARRAYSIZE(loopModes))) {
            item->loopMode = static_cast<LoopMode>(curLoop);
            changed = true;
        }

        ImGui::SameLine();
        if (theme::GlassButton("Export .dsrpack Preset", ImVec2(175, 30), true)) {
            wchar_t pathBuf[MAX_PATH] = L"preset.dsrpack";
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = st.hwnd;
            ofn.lpstrFilter = L"DSRWall Preset Pack\0*.dsrpack\0";
            ofn.lpstrFile = pathBuf;
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrDefExt = L"dsrpack";
            ofn.Flags = OFN_OVERWRITEPROMPT;
            if (GetSaveFileNameW(&ofn)) {
                ExportDSRPack(pathBuf, *item);
            }
        }
        ImGui::SameLine();
        if (theme::GlassButton("Import .dsrpack", ImVec2(140, 30), false)) {
            wchar_t pathBuf[MAX_PATH]{};
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = st.hwnd;
            ofn.lpstrFilter = L"DSRWall Preset Pack\0*.dsrpack\0";
            ofn.lpstrFile = pathBuf;
            ofn.nMaxFile = MAX_PATH;
            ofn.Flags = OFN_FILEMUSTEXIST;
            if (GetOpenFileNameW(&ofn)) {
                WallpaperItem imported = *item;
                if (ImportDSRPack(pathBuf, imported)) {
                    item->visuals = imported.visuals;
                    item->display = imported.display;
                    item->trimStartMs = imported.trimStartMs;
                    item->trimEndMs = imported.trimEndMs;
                    item->loopMode = imported.loopMode;
                    changed = true;
                }
            }
        }
    }
    theme::EndGlassCard();

    if (changed) {
        st.ApplyAndSync();
    }
}

} // namespace dsr

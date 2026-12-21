#include "glass_theme.hpp"
#include <algorithm>

namespace dsr {

void RenderTelemetryTab(StudioState& st) {
    const auto& t = st.telemetry;
    float halfW = (ImGui::GetContentRegionAvail().x - 16.0f) * 0.5f;

    if (theme::BeginGlassCard("##ram_vram_split", "Background Engine RAM & VRAM Telemetry", ImVec2(halfW, 215.0f))) {
        bool under20 = t.daemonPrivateRamMB < 20.0;
        theme::StatusPill(under20 ? "TARGET MET: < 20 MB ENGINE RAM" : "RAM ABOVE 20 MB TARGET",
            under20 ? theme::kEmerald : theme::kAmber);
        ImGui::Spacing();

        ImGui::Text("Engine Private Working Set:  %.2f MB", t.daemonPrivateRamMB);
        ImGui::ProgressBar(static_cast<float>((std::min)(t.daemonPrivateRamMB / 25.0, 1.0)), ImVec2(-1, 12), "");

        ImGui::Text("Total Working Set:           %.2f MB", t.daemonWorkingSetMB);
        ImGui::Text("GPU Dedicated VRAM:          %.1f MB  |  Shared: %.1f MB", t.gpuDedicatedVramMB, t.gpuSharedVramMB);

        ImGui::Spacing();
        if (theme::GlassButton("Trim Working Set Now", ImVec2(210, 28), true)) {
            if (st.onTrimMemory) st.onTrimMemory();
        }
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, 16.0f);

    if (theme::BeginGlassCard("##codec_watchdog", "Playback Pipeline & Desktop Host Health", ImVec2(halfW, 215.0f))) {
        theme::StatusPill(
            t.hardwareDecode ? "GPU HARDWARE PIPELINE ACTIVE" : "SOFTWARE FALLBACK",
            t.hardwareDecode ? theme::kEmerald : theme::kRose);
        ImGui::Spacing();

        ImGui::Text("Active Engine:      %s", t.codecName);
        ImGui::Text("Desktop Host Path:  %s", t.winHostMode);
        ImGui::Text("Output Resolution:  %ux%u (Source: %ux%u)", t.outputWidth, t.outputHeight, t.sourceWidth, t.sourceHeight);
        ImGui::Text("Frame Pacing:       %.1f / %.0f FPS  (%.2f ms)", t.currentFps, t.targetFps, t.frameTimeMs);
        ImGui::Text("Total Frames:       %llu   |   Dropped: %llu",
            static_cast<unsigned long long>(t.totalFrames),
            static_cast<unsigned long long>(t.droppedFrames));
    }
    theme::EndGlassCard();

    ImGui::Spacing();

    if (theme::BeginGlassCard("##sparklines", "Live FPS, Frame Time & Background Engine Memory", ImVec2(0, 200.0f))) {
        float w = (ImGui::GetContentRegionAvail().x - 24.0f) / 3.0f;
        theme::DrawSparkline("Rendered FPS", st.fpsHistory, 0.0f, 144.0f, theme::kPurpleBright, ImVec2(w, 130.0f));
        ImGui::SameLine(0.0f, 12.0f);
        theme::DrawSparkline("Frame Time (ms)", st.frameTimeHistory, 0.0f, 40.0f, theme::kNeonOrchid, ImVec2(w, 130.0f));
        ImGui::SameLine(0.0f, 12.0f);
        theme::DrawSparkline("Engine Private RAM (MB)", st.ramHistory, 0.0f, 25.0f, theme::kEmerald, ImVec2(w, 130.0f));
    }
    theme::EndGlassCard();
}

} // namespace dsr

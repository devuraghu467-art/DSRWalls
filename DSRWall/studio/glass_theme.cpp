#include "glass_theme.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_map>

namespace dsr {

float SpringFloat::Update(float dt, float stiffness, float damping) {
    float clampedDt = (std::min)(dt, 0.05f);
    float force = (target - value) * stiffness;
    velocity += (force - velocity * damping) * clampedDt;
    value += velocity * clampedDt;
    return value;
}

WallpaperItem* StudioState::GetActiveWallpaper() {
    for (auto& w : config.library) {
        if (w.id == config.activeWallpaperId) return &w;
    }
    return config.library.empty() ? nullptr : &config.library[0];
}

void StudioState::ApplyAndSync() {
    SaveConfig(config);
    configDirty = false;
    if (ipc.EnsureDaemonRunning()) {
        daemonOnline = ipc.ReloadConfig(&telemetry);
    }
}

namespace {
BOOL CALLBACK StudioMonEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM lp) {
    auto* list = reinterpret_cast<std::vector<MonitorDisplayInfo>*>(lp);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) return TRUE;

    MonitorDisplayInfo info;
    info.index = static_cast<uint32_t>(list->size());
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) {
        info.width = dm.dmPelsWidth;
        info.height = dm.dmPelsHeight;
        info.refreshHz = dm.dmDisplayFrequency > 0 ? dm.dmDisplayFrequency : 60;
    } else {
        info.width = static_cast<uint32_t>(mi.rcMonitor.right - mi.rcMonitor.left);
        info.height = static_cast<uint32_t>(mi.rcMonitor.bottom - mi.rcMonitor.top);
    }
    info.name = "Display " + std::to_string(info.index + 1) + " (" +
        std::to_string(info.width) + "x" + std::to_string(info.height) + " @ " +
        std::to_string(info.refreshHz) + "Hz)";
    list->push_back(std::move(info));
    return TRUE;
}
} // namespace

void StudioState::RefreshMonitors() {
    monitors.clear();
    EnumDisplayMonitors(nullptr, nullptr, StudioMonEnumProc, reinterpret_cast<LPARAM>(&monitors));
}

namespace theme {

static std::unordered_map<ImGuiID, float> g_toggleAnims;
static ImVec2 g_cardPos{};
static ImVec2 g_cardSize{};
static bool g_cardGlow = false;

void ApplyImGuiPurpleGlassStyle() {
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowRounding = 14.0f;
    s.ChildRounding = 14.0f;
    s.FrameRounding = 10.0f;
    s.PopupRounding = 12.0f;
    s.ScrollbarRounding = 10.0f;
    s.GrabRounding = 8.0f;
    s.TabRounding = 10.0f;
    s.WindowPadding = ImVec2(16, 16);
    s.FramePadding = ImVec2(12, 7);
    s.ItemSpacing = ImVec2(10, 10);
    s.ScrollbarSize = 8.0f;
    s.WindowBorderSize = 0.0f;
    s.FrameBorderSize = 1.0f;

    ImVec4* c = s.Colors;
    c[ImGuiCol_Text]                 = ImVec4(0.96f, 0.95f, 1.00f, 1.00f);
    c[ImGuiCol_TextDisabled]         = ImVec4(0.68f, 0.63f, 0.80f, 0.65f);
    c[ImGuiCol_WindowBg]             = ImVec4(0.035f, 0.024f, 0.071f, 0.72f);
    c[ImGuiCol_ChildBg]              = ImVec4(0.094f, 0.063f, 0.173f, 0.56f);
    c[ImGuiCol_PopupBg]              = ImVec4(0.075f, 0.047f, 0.145f, 0.94f);
    c[ImGuiCol_Border]               = ImVec4(0.847f, 0.706f, 0.996f, 0.18f);
    c[ImGuiCol_FrameBg]              = ImVec4(0.129f, 0.086f, 0.235f, 0.75f);
    c[ImGuiCol_FrameBgHovered]       = ImVec4(0.200f, 0.125f, 0.365f, 0.85f);
    c[ImGuiCol_FrameBgActive]        = ImVec4(0.576f, 0.200f, 0.918f, 0.45f);
    c[ImGuiCol_Button]               = ImVec4(0.165f, 0.105f, 0.305f, 0.80f);
    c[ImGuiCol_ButtonHovered]        = ImVec4(0.576f, 0.200f, 0.918f, 0.75f);
    c[ImGuiCol_ButtonActive]         = ImVec4(0.659f, 0.333f, 0.969f, 0.95f);
    c[ImGuiCol_SliderGrab]           = ImVec4(0.753f, 0.518f, 0.988f, 1.00f);
    c[ImGuiCol_SliderGrabActive]     = ImVec4(0.910f, 0.780f, 1.000f, 1.00f);
    c[ImGuiCol_CheckMark]            = ImVec4(0.753f, 0.518f, 0.988f, 1.00f);
    c[ImGuiCol_Header]               = ImVec4(0.576f, 0.200f, 0.918f, 0.45f);
    c[ImGuiCol_HeaderHovered]        = ImVec4(0.659f, 0.333f, 0.969f, 0.65f);
    c[ImGuiCol_HeaderActive]         = ImVec4(0.753f, 0.518f, 0.988f, 0.80f);
    c[ImGuiCol_ScrollbarBg]          = ImVec4(0.05f, 0.03f, 0.10f, 0.40f);
    c[ImGuiCol_ScrollbarGrab]        = ImVec4(0.58f, 0.20f, 0.92f, 0.45f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.75f, 0.52f, 0.99f, 0.75f);
}

void DrawAmbientLiquidOrbs(ImDrawList* dl, ImVec2 origin, ImVec2 size, float t) {
    auto drawOrb = [&](ImVec2 center, float radius, ImU32 coreCol) {
        for (int ring = 5; ring >= 1; --ring) {
            float r = radius * (static_cast<float>(ring) / 5.0f);
            uint8_t a = static_cast<uint8_t>(26 / ring);
            ImU32 col = (coreCol & 0x00FFFFFF) | (static_cast<ImU32>(a) << 24);
            dl->AddCircleFilled(center, r, col, 40);
        }
    };

    ImVec2 orb1(
        origin.x + size.x * (0.24f + 0.10f * std::sin(t * 0.32f)),
        origin.y + size.y * (0.28f + 0.09f * std::cos(t * 0.27f)));
    ImVec2 orb2(
        origin.x + size.x * (0.78f + 0.09f * std::cos(t * 0.24f)),
        origin.y + size.y * (0.72f + 0.11f * std::sin(t * 0.29f)));
    ImVec2 orb3(
        origin.x + size.x * (0.55f + 0.12f * std::sin(t * 0.19f + 1.4f)),
        origin.y + size.y * (0.18f + 0.08f * std::cos(t * 0.22f)));

    drawOrb(orb1, size.y * 0.42f, IM_COL32(147, 51, 234, 255));
    drawOrb(orb2, size.y * 0.48f, IM_COL32(99, 102, 241, 255));
    drawOrb(orb3, size.y * 0.34f, IM_COL32(192, 132, 252, 255));
}

void DrawVectorIcon(ImDrawList* dl, int iconIndex, ImVec2 c, float r, ImU32 col) {
    float th = 1.7f;
    switch (iconIndex) {
    case 0: // Library (2x2 rounded grid)
        for (int gx = 0; gx < 2; ++gx) {
            for (int gy = 0; gy < 2; ++gy) {
                ImVec2 p0(c.x - r * 0.72f + gx * r * 0.82f, c.y - r * 0.72f + gy * r * 0.82f);
                ImVec2 p1(p0.x + r * 0.62f, p0.y + r * 0.62f);
                dl->AddRect(p0, p1, col, 2.5f, 0, th);
            }
        }
        break;
    case 1: // Studio Editor (sliders)
        for (int i = -1; i <= 1; ++i) {
            float y = c.y + i * r * 0.52f;
            dl->AddLine(ImVec2(c.x - r * 0.75f, y), ImVec2(c.x + r * 0.75f, y), col, th);
            float kx = c.x + (i == 0 ? 0.28f : -0.25f) * r;
            dl->AddCircleFilled(ImVec2(kx, y), r * 0.18f, col);
        }
        break;
    case 2: // Display & FPS (monitor)
        dl->AddRect(ImVec2(c.x - r * 0.8f, c.y - r * 0.6f), ImVec2(c.x + r * 0.8f, c.y + r * 0.45f), col, 2.5f, 0, th);
        dl->AddLine(ImVec2(c.x - r * 0.35f, c.y + r * 0.7f), ImVec2(c.x + r * 0.35f, c.y + r * 0.7f), col, th);
        dl->AddLine(ImVec2(c.x, c.y + r * 0.45f), ImVec2(c.x, c.y + r * 0.7f), col, th);
        break;
    case 3: // Power & Automation (lightning bolt)
        {
            ImVec2 pts[4] = {
                ImVec2(c.x + r * 0.12f, c.y - r * 0.8f),
                ImVec2(c.x - r * 0.45f, c.y + r * 0.05f),
                ImVec2(c.x + r * 0.45f, c.y - r * 0.05f),
                ImVec2(c.x - r * 0.12f, c.y + r * 0.8f)
            };
            dl->AddPolyline(pts, 4, col, 0, th);
        }
        break;
    case 4: // Telemetry (pulse waveform)
        {
            ImVec2 pts[6] = {
                ImVec2(c.x - r * 0.82f, c.y),
                ImVec2(c.x - r * 0.42f, c.y),
                ImVec2(c.x - r * 0.18f, c.y - r * 0.65f),
                ImVec2(c.x + r * 0.18f, c.y + r * 0.55f),
                ImVec2(c.x + r * 0.42f, c.y),
                ImVec2(c.x + r * 0.82f, c.y)
            };
            dl->AddPolyline(pts, 6, col, 0, th);
        }
        break;
    default: // Settings (gear ring)
        dl->AddCircle(c, r * 0.48f, col, 16, th);
        dl->AddCircle(c, r * 0.18f, col, 12, th);
        break;
    }
}

bool BeginGlassCard(const char* id, const char* title, ImVec2 size, bool hoverGlow) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.094f, 0.063f, 0.173f, 0.58f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 14));

    bool open = ImGui::BeginChild(id, size, true, ImGuiWindowFlags_NoScrollbar);
    g_cardPos = ImGui::GetWindowPos();
    g_cardSize = ImGui::GetWindowSize();
    g_cardGlow = hoverGlow;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    // Specular liquid glass top-edge highlight
    dl->AddLine(
        ImVec2(g_cardPos.x + 14.0f, g_cardPos.y + 1.0f),
        ImVec2(g_cardPos.x + g_cardSize.x - 14.0f, g_cardPos.y + 1.0f),
        IM_COL32(233, 213, 255, 72), 1.0f);

    if (hoverGlow && ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem)) {
        dl->AddRect(g_cardPos, ImVec2(g_cardPos.x + g_cardSize.x, g_cardPos.y + g_cardSize.y),
            IM_COL32(192, 132, 252, 135), 14.0f, 0, 1.5f);
    }

    if (title && *title) {
        ImGui::TextColored(ImVec4(0.92f, 0.87f, 1.0f, 1.0f), "%s", title);
        ImGui::Spacing();
    }
    return open;
}

void EndGlassCard() {
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

bool GlassToggle(const char* label, bool* v, const char* hint) {
    ImGui::PushID(label);
    ImGuiID id = ImGui::GetID("##toggle");
    float& anim = g_toggleAnims[id];
    float dt = ImGui::GetIO().DeltaTime;
    float target = *v ? 1.0f : 0.0f;
    anim += (target - anim) * (std::min)(1.0f, dt * 14.0f);

    ImVec2 p = ImGui::GetCursorScreenPos();
    float w = 42.0f, h = 22.0f;
    ImGui::InvisibleButton("##btn", ImVec2(w, h));
    bool clicked = ImGui::IsItemClicked();
    if (clicked) *v = !*v;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImU32 bgOff = IM_COL32(42, 30, 68, 220);
    ImU32 bgOn = IM_COL32(147, 51, 234, 240);
    ImU32 trackCol = ImGui::ColorConvertFloat4ToU32(ImVec4(
        ((bgOff >> 0) & 0xFF) / 255.0f * (1.0f - anim) + ((bgOn >> 0) & 0xFF) / 255.0f * anim,
        ((bgOff >> 8) & 0xFF) / 255.0f * (1.0f - anim) + ((bgOn >> 8) & 0xFF) / 255.0f * anim,
        ((bgOff >> 16) & 0xFF) / 255.0f * (1.0f - anim) + ((bgOn >> 16) & 0xFF) / 255.0f * anim,
        0.92f));
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), trackCol, h * 0.5f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), IM_COL32(216, 180, 254, 70), h * 0.5f);

    float kx = p.x + 11.0f + anim * (w - 22.0f);
    dl->AddCircleFilled(ImVec2(kx, p.y + h * 0.5f), 8.0f, IM_COL32(250, 245, 255, 255));

    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(label);
    if (hint && ImGui::IsItemHovered()) {
        ImGui::SetTooltip("%s", hint);
    }
    ImGui::PopID();
    return clicked;
}

bool GlassButton(const char* label, ImVec2 size, bool primary) {
    if (primary) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.576f, 0.200f, 0.918f, 0.88f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.659f, 0.333f, 0.969f, 0.96f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0.753f, 0.518f, 0.988f, 1.00f));
    }
    bool pressed = ImGui::Button(label, size);
    if (primary) ImGui::PopStyleColor(3);
    return pressed;
}

void StatusPill(const char* text, ImU32 dotColor, ImU32 bgTint) {
    ImVec2 textSz = ImGui::CalcTextSize(text);
    ImVec2 p = ImGui::GetCursorScreenPos();
    float padX = 10.0f, padY = 5.0f;
    float w = textSz.x + padX * 2.0f + 14.0f;
    float h = textSz.y + padY * 2.0f;

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), bgTint, h * 0.5f);
    dl->AddRect(p, ImVec2(p.x + w, p.y + h), IM_COL32(216, 180, 254, 55), h * 0.5f);
    dl->AddCircleFilled(ImVec2(p.x + padX + 3.0f, p.y + h * 0.5f), 4.0f, dotColor);
    dl->AddText(ImVec2(p.x + padX + 12.0f, p.y + padY), kTextPrimary, text);
    ImGui::Dummy(ImVec2(w, h));
}

void DrawSparkline(const char* label, const std::deque<float>& values, float minVal, float maxVal, ImU32 lineCol, ImVec2 size) {
    ImGui::TextColored(ImVec4(0.75f, 0.68f, 0.90f, 1.0f), "%s", label);
    ImVec2 p = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(14, 9, 28, 190), 10.0f);
    dl->AddRect(p, ImVec2(p.x + size.x, p.y + size.y), IM_COL32(216, 180, 254, 42), 10.0f);

    if (values.size() >= 2) {
        std::vector<ImVec2> pts;
        pts.reserve(values.size());
        float range = (std::max)(maxVal - minVal, 0.001f);
        for (size_t i = 0; i < values.size(); ++i) {
            float t = static_cast<float>(i) / static_cast<float>(values.size() - 1);
            float norm = std::clamp((values[i] - minVal) / range, 0.0f, 1.0f);
            pts.emplace_back(p.x + 6.0f + t * (size.x - 12.0f), p.y + size.y - 6.0f - norm * (size.y - 12.0f));
        }
        dl->AddPolyline(pts.data(), static_cast<int>(pts.size()), lineCol, 0, 2.0f);
    }
    ImGui::Dummy(size);
}

} // namespace theme
} // namespace dsr

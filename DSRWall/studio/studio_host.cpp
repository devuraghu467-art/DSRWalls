#include "studio_host.hpp"
#include <dwmapi.h>
#include <shellapi.h>
#include <dxgi1_2.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <algorithm>
#include <vector>

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace dsr {

namespace {
constexpr wchar_t kStudioClassName[] = L"DSRWallStudioWindowClass";
} // namespace

StudioHost::~StudioHost() {
    Shutdown();
}

void StudioHost::CreateRenderTarget() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> bb;
    if (m_swapChain && SUCCEEDED(m_swapChain->GetBuffer(0, IID_PPV_ARGS(&bb)))) {
        m_device->CreateRenderTargetView(bb.Get(), nullptr, &m_rtv);
    }
}

bool StudioHost::CreateDeviceD3D(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL fl{};
    const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    if (FAILED(D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
        levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
        &sd, &m_swapChain, &m_device, &fl, &m_ctx))) {
        return false;
    }
    CreateRenderTarget();
    return m_rtv != nullptr;
}

void StudioHost::ApplyDwmLiquidGlass(HWND hwnd) {
    BOOL dark = TRUE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    int acrylicBackdrop = 3; // DWMSBT_TRANSIENTWINDOW (Acrylic)
    if (FAILED(DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &acrylicBackdrop, sizeof(acrylicBackdrop)))) {
        int mica = 2;
        DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE, &mica, sizeof(mica));
    }
    MARGINS margins = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);
}

bool StudioHost::Open(HINSTANCE hInst, const DSRConfig& cfg, const Callbacks& cb) {
    if (m_isOpen && m_hwnd) {
        if (IsIconic(m_hwnd)) ShowWindow(m_hwnd, SW_RESTORE);
        ShowWindow(m_hwnd, SW_SHOW);
        SetForegroundWindow(m_hwnd);
        return true;
    }

    m_hInst = hInst;
    m_closeRequested = false;

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = m_hInst;
    wc.lpszClassName = kStudioClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    m_hwnd = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        kStudioClassName,
        L"DSRWall Studio",
        WS_OVERLAPPEDWINDOW,
        120, 80, 1280, 820,
        nullptr, nullptr, m_hInst, this);

    if (!m_hwnd || !CreateDeviceD3D(m_hwnd)) {
        if (m_hwnd) {
            DestroyWindow(m_hwnd);
            m_hwnd = nullptr;
        }
        UnregisterClassW(kStudioClassName, m_hInst);
        return false;
    }

    ApplyDwmLiquidGlass(m_hwnd);
    ShowWindow(m_hwnd, SW_SHOWNORMAL);
    UpdateWindow(m_hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // Zero SSD disk churn
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    UINT dpi = GetDpiForWindow(m_hwnd);
    float fontPx = 16.5f * (static_cast<float>(dpi) / 96.0f);
    if (GetFileAttributesW(L"C:\\Windows\\Fonts\\SegUIVar.ttf") != INVALID_FILE_ATTRIBUTES) {
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\SegUIVar.ttf", fontPx);
    } else if (GetFileAttributesW(L"C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES) {
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontPx);
    } else {
        io.Fonts->AddFontDefault();
    }

    theme::ApplyImGuiPurpleGlassStyle();
    ImGui_ImplWin32_Init(m_hwnd);
    ImGui_ImplDX11_Init(m_device.Get(), m_ctx.Get());

    m_state = std::make_unique<StudioState>();
    m_state->d3dDevice = m_device.Get();
    m_state->hwnd = m_hwnd;
    m_state->config = cfg;
    m_state->daemonOnline = true;
    m_state->onApplyConfig = cb.onApplyConfig;
    m_state->onNextWallpaper = cb.onNextWallpaper;
    m_state->onTrimMemory = cb.onTrimMemory;
    m_state->RefreshMonitors();
    m_state->navIndicatorY.Snap(0.0f);
    m_state->tabFadeAlpha.Snap(1.0f);

    m_totalTime = 0.0f;
    m_isOpen = true;
    return true;
}

void StudioHost::Shutdown() {
    if (!m_isOpen && !m_hwnd) return;

    FreeStudioThumbnails();

    if (ImGui::GetCurrentContext()) {
        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
    }

    m_state.reset();
    m_rtv.Reset();
    m_swapChain.Reset();
    m_ctx.Reset();
    m_device.Reset();

    if (m_hwnd) {
        DestroyWindow(m_hwnd);
        m_hwnd = nullptr;
    }
    if (m_hInst) {
        UnregisterClassW(kStudioClassName, m_hInst);
    }

    m_isOpen = false;
    m_closeRequested = false;
}

void StudioHost::SyncConfigFromEngine(const DSRConfig& cfg) {
    if (m_state) {
        m_state->config = cfg;
    }
}

void StudioHost::RenderFrame(const TelemetrySnapshot& telemetry) {
    if (!m_isOpen || !m_state || !m_hwnd || IsIconic(m_hwnd)) return;

    m_state->telemetry = telemetry;
    m_state->daemonOnline = true;

    ULONGLONG now = GetTickCount64();
    if (now - m_state->lastTelemetryPollTick >= 250) {
        m_state->lastTelemetryPollTick = now;
        auto pushHist = [](std::deque<float>& q, float v) {
            q.push_back(v);
            if (q.size() > 60) q.pop_front();
        };
        pushHist(m_state->fpsHistory, telemetry.currentFps);
        pushHist(m_state->frameTimeHistory, telemetry.frameTimeMs);
        pushHist(m_state->ramHistory, static_cast<float>(telemetry.daemonPrivateRamMB));
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    float dt = ImGui::GetIO().DeltaTime;
    m_totalTime += dt;

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::Begin("##DSRWallRoot", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus);

    ImDrawList* bgDl = ImGui::GetWindowDrawList();
    theme::DrawAmbientLiquidOrbs(bgDl, vp->Pos, vp->Size, m_totalTime);

    // Top Floating Glass Header Bar
    if (theme::BeginGlassCard("##top_header", nullptr, ImVec2(0, 64))) {
        ImGui::TextColored(ImVec4(0.84f, 0.68f, 1.0f, 1.0f), "DSRWALL");
        ImGui::SameLine(0, 18);

        const auto* active = m_state->GetActiveWallpaper();
        std::string activeTitle = active ? active->title : "No Wallpaper Selected";
        theme::StatusPill(activeTitle.c_str(), theme::kPurpleBright);
        ImGui::SameLine();

        bool alwaysOn = m_state->config.power.alwaysOnDefault;
        theme::StatusPill(alwaysOn ? "Continuous Play" : "Auto-Pause",
            alwaysOn ? theme::kEmerald : theme::kAmber);
        ImGui::SameLine();

        if (telemetry.gamePaused) {
            theme::StatusPill("Game Active: Stopped", theme::kAmber);
        } else {
            theme::StatusPill("< 20 MB Tray · Low Heat", theme::kEmerald);
        }
        ImGui::SameLine();

        ImGui::SetCursorPosX((std::max)(ImGui::GetCursorPosX() + 12.0f, ImGui::GetWindowWidth() - 418.0f));
        bool stopOnGame = m_state->config.power.pauseWhenGameRunning;
        if (theme::GlassButton(stopOnGame ? "Stop on Game: ON" : "Stop on Game: OFF", ImVec2(158, 30), stopOnGame)) {
            m_state->config.power.pauseWhenGameRunning = !m_state->config.power.pauseWhenGameRunning;
            m_state->ApplyAndSync();
        }
        ImGui::SameLine();
        bool boost = m_state->config.power.performanceBoost;
        if (theme::GlassButton(boost ? "Eco Cool: ON" : "Eco Cool Mode", ImVec2(150, 30), boost)) {
            m_state->config.power.performanceBoost = !m_state->config.power.performanceBoost;
            m_state->ApplyAndSync();
        }
        ImGui::SameLine();
        if (theme::GlassButton("Next", ImVec2(72, 30), false)) {
            if (m_state->onNextWallpaper) m_state->onNextWallpaper();
        }
    }
    theme::EndGlassCard();

    ImGui::Spacing();

    // Left Navigation Rail + Main Content Pane
    float bodyH = ImGui::GetContentRegionAvail().y;
    if (theme::BeginGlassCard("##nav_rail", nullptr, ImVec2(220.0f, bodyH))) {
        const char* navLabels[] = {
            "Library", "Playback & Cooling", "Settings"
        };
        const int iconMap[] = { 0, 2, 5 };

        float rowH = 44.0f;
        float baseY = ImGui::GetCursorScreenPos().y;
        m_state->navIndicatorY.target = static_cast<float>(m_state->activeTab) * (rowH + 8.0f);
        float pillY = baseY + m_state->navIndicatorY.Update(dt);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 railPos = ImGui::GetWindowPos();
        dl->AddRectFilled(
            ImVec2(railPos.x + 12.0f, pillY),
            ImVec2(railPos.x + 208.0f, pillY + rowH),
            IM_COL32(147, 51, 234, 92), 10.0f);
        dl->AddRect(
            ImVec2(railPos.x + 12.0f, pillY),
            ImVec2(railPos.x + 208.0f, pillY + rowH),
            IM_COL32(192, 132, 252, 145), 10.0f);

        for (int i = 0; i < 3; ++i) {
            ImVec2 p = ImGui::GetCursorScreenPos();
            ImGui::PushID(i);
            if (ImGui::InvisibleButton("##nav_btn", ImVec2(190.0f, rowH))) {
                if (m_state->activeTab != i) {
                    m_state->activeTab = i;
                    m_state->tabFadeAlpha.Snap(0.15f);
                    m_state->tabFadeAlpha.target = 1.0f;
                }
            }
            ImU32 iconCol = (m_state->activeTab == i) ? theme::kNeonOrchid : theme::kTextMuted;
            theme::DrawVectorIcon(dl, iconMap[i], ImVec2(p.x + 20.0f, p.y + rowH * 0.5f), 9.0f, iconCol);
            dl->AddText(ImVec2(p.x + 42.0f, p.y + (rowH - ImGui::GetFontSize()) * 0.5f),
                (m_state->activeTab == i) ? theme::kTextPrimary : theme::kTextMuted, navLabels[i]);
            ImGui::PopID();
        }

        ImGui::SetCursorPosY(bodyH - 66.0f);
        ImGui::Separator();
        theme::StatusPill("Close [X] -> Tray (<20 MB)", theme::kEmerald);
    }
    theme::EndGlassCard();

    ImGui::SameLine(0.0f, 14.0f);

    float alpha = m_state->tabFadeAlpha.Update(dt, 240.0f, 26.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::clamp(alpha, 0.1f, 1.0f));
    ImGui::BeginChild("##main_content", ImVec2(0, bodyH), ImGuiChildFlags_None);
    switch (m_state->activeTab) {
    case 0: RenderLibraryTab(*m_state); break;
    case 1: RenderDisplayFpsTab(*m_state); break;
    default: RenderSettingsTab(*m_state); break;
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();

    ImGui::End();

    ImGui::Render();
    const float clearCol[4] = { 0.035f, 0.024f, 0.071f, 0.72f };
    m_ctx->OMSetRenderTargets(1, m_rtv.GetAddressOf(), nullptr);
    m_ctx->ClearRenderTargetView(m_rtv.Get(), clearCol);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    m_swapChain->Present(0, 0);
}

LRESULT CALLBACK StudioHost::WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    StudioHost* self = nullptr;
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        self = reinterpret_cast<StudioHost*>(cs->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        self->m_hwnd = hwnd;
    } else {
        self = reinterpret_cast<StudioHost*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (ImGui::GetCurrentContext() && ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) {
        return true;
    }
    if (self) {
        return self->HandleMessage(msg, wp, lp);
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

LRESULT StudioHost::HandleMessage(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_SIZE:
        if (m_device && m_swapChain && wp != SIZE_MINIMIZED) {
            m_rtv.Reset();
            m_swapChain->ResizeBuffers(0, LOWORD(lp), HIWORD(lp), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;

    case WM_DROPFILES:
        if (m_state) {
            HDROP hDrop = reinterpret_cast<HDROP>(wp);
            UINT count = DragQueryFileW(hDrop, 0xFFFFFFFF, nullptr, 0);
            std::vector<std::wstring> files;
            for (UINT i = 0; i < count; ++i) {
                wchar_t path[MAX_PATH]{};
                if (DragQueryFileW(hDrop, i, path, MAX_PATH)) {
                    files.emplace_back(path);
                }
            }
            DragFinish(hDrop);
            AddMediaFilesToLibrary(*m_state, files);
        }
        return 0;

    case WM_CLOSE:
        // Hide/unload Studio window cleanly to stay < 20 MB in system tray (do NOT exit app!)
        m_closeRequested = true;
        return 0;
    }
    return DefWindowProcW(m_hwnd, msg, wp, lp);
}

} // namespace dsr

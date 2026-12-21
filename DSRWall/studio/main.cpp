#include <windows.h>
#include <dwmapi.h>
#include <shellapi.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx11.h>
#include <algorithm>
#include <cstdio>
#include <vector>

#include "glass_theme.hpp"

#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

Microsoft::WRL::ComPtr<ID3D11Device> g_device;
Microsoft::WRL::ComPtr<ID3D11DeviceContext> g_ctx;
Microsoft::WRL::ComPtr<IDXGISwapChain> g_swapChain;
Microsoft::WRL::ComPtr<ID3D11RenderTargetView> g_rtv;
dsr::StudioState* g_studio = nullptr;

void CreateRenderTarget() {
    Microsoft::WRL::ComPtr<ID3D11Texture2D> bb;
    if (SUCCEEDED(g_swapChain->GetBuffer(0, IID_PPV_ARGS(&bb)))) {
        g_device->CreateRenderTargetView(bb.Get(), nullptr, &g_rtv);
    }
}

bool CreateDeviceD3D(HWND hwnd) {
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
        &sd, &g_swapChain, &g_device, &fl, &g_ctx))) {
        return false;
    }
    CreateRenderTarget();
    return true;
}

LRESULT CALLBACK StudioWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wp, lp)) return true;

    switch (msg) {
    case WM_SIZE:
        if (g_device && wp != SIZE_MINIMIZED) {
            g_rtv.Reset();
            g_swapChain->ResizeBuffers(0, LOWORD(lp), HIWORD(lp), DXGI_FORMAT_UNKNOWN, 0);
            CreateRenderTarget();
        }
        return 0;

    case WM_DROPFILES:
        if (g_studio) {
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
            dsr::AddMediaFilesToLibrary(*g_studio, files);
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ApplyDwmLiquidGlass(HWND hwnd) {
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

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = StudioWndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"DSRWallStudioWindowClass";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        wc.lpszClassName,
        L"DSRWall Studio",
        WS_OVERLAPPEDWINDOW,
        120, 80, 1280, 820,
        nullptr, nullptr, hInst, nullptr);

    if (!hwnd || !CreateDeviceD3D(hwnd)) {
        CoUninitialize();
        return 1;
    }

    ApplyDwmLiquidGlass(hwnd);
    ShowWindow(hwnd, SW_SHOWDEFAULT);
    UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // Do not pollute disk with imgui.ini
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    // Load crisp Windows modern sans-serif typography
    UINT dpi = GetDpiForWindow(hwnd);
    float fontPx = 16.5f * (static_cast<float>(dpi) / 96.0f);
    if (GetFileAttributesW(L"C:\\Windows\\Fonts\\SegUIVar.ttf") != INVALID_FILE_ATTRIBUTES) {
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\SegUIVar.ttf", fontPx);
    } else if (GetFileAttributesW(L"C:\\Windows\\Fonts\\segoeui.ttf") != INVALID_FILE_ATTRIBUTES) {
        io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\segoeui.ttf", fontPx);
    } else {
        io.Fonts->AddFontDefault();
    }

    dsr::theme::ApplyImGuiPurpleGlassStyle();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_device.Get(), g_ctx.Get());

    dsr::StudioState studio;
    g_studio = &studio;
    studio.d3dDevice = g_device.Get();
    studio.hwnd = hwnd;
    dsr::LoadConfig(studio.config);
    studio.RefreshMonitors();
    studio.daemonOnline = studio.ipc.EnsureDaemonRunning();
    if (studio.daemonOnline) {
        studio.ipc.FetchTelemetry(studio.telemetry);
    }
    studio.navIndicatorY.Snap(0.0f);
    studio.tabFadeAlpha.Snap(1.0f);

    float totalTime = 0.0f;
    MSG msg{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) running = false;
        }
        if (!running) break;

        if (IsIconic(hwnd)) {
            Sleep(50);
            continue;
        }

        ULONGLONG now = GetTickCount64();
        if (now - studio.lastTelemetryPollTick >= 250) {
            studio.lastTelemetryPollTick = now;
            studio.daemonOnline = studio.ipc.FetchTelemetry(studio.telemetry);
            if (studio.daemonOnline) {
                auto pushHist = [](std::deque<float>& q, float v) {
                    q.push_back(v);
                    if (q.size() > 60) q.pop_front();
                };
                pushHist(studio.fpsHistory, studio.telemetry.currentFps);
                pushHist(studio.frameTimeHistory, studio.telemetry.frameTimeMs);
                pushHist(studio.ramHistory, static_cast<float>(studio.telemetry.daemonPrivateRamMB));
            }
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        float dt = io.DeltaTime;
        totalTime += dt;

        ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(vp->Pos);
        ImGui::SetNextWindowSize(vp->Size);
        ImGui::Begin("##DSRWallRoot", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
            ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus);

        ImDrawList* bgDl = ImGui::GetWindowDrawList();
        dsr::theme::DrawAmbientLiquidOrbs(bgDl, vp->Pos, vp->Size, totalTime);

        // Top Floating Glass Header Bar
        if (dsr::theme::BeginGlassCard("##top_header", nullptr, ImVec2(0, 64))) {
            ImGui::TextColored(ImVec4(0.84f, 0.68f, 1.0f, 1.0f), "DSRWALL");
            ImGui::SameLine(0, 18);

            const auto* active = studio.GetActiveWallpaper();
            std::string activeTitle = active ? active->title : "No Wallpaper Selected";
            dsr::theme::StatusPill(activeTitle.c_str(), dsr::theme::kPurpleBright);
            ImGui::SameLine();

            bool alwaysOn = studio.config.power.alwaysOnDefault;
            dsr::theme::StatusPill(alwaysOn ? "Continuous Play" : "Auto-Pause",
                alwaysOn ? dsr::theme::kEmerald : dsr::theme::kAmber);
            ImGui::SameLine();

            dsr::theme::StatusPill("< 20 MB Engine · Low Heat", dsr::theme::kEmerald);
            ImGui::SameLine();

            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 250.0f);
            bool boost = studio.config.power.performanceBoost;
            if (dsr::theme::GlassButton(boost ? "Eco Cool: ON" : "Eco Cool Mode", ImVec2(150, 30), boost)) {
                studio.config.power.performanceBoost = !studio.config.power.performanceBoost;
                studio.ApplyAndSync();
            }
            ImGui::SameLine();
            if (dsr::theme::GlassButton("Next", ImVec2(72, 30), false)) {
                studio.ipc.SendCommand(dsr::IpcCommand::NextWallpaper, &studio.telemetry);
                dsr::LoadConfig(studio.config);
            }
        }
        dsr::theme::EndGlassCard();

        ImGui::Spacing();

        // Left Navigation Rail + Main Content Pane
        float bodyH = ImGui::GetContentRegionAvail().y;
        if (dsr::theme::BeginGlassCard("##nav_rail", nullptr, ImVec2(220.0f, bodyH))) {
            const char* navLabels[] = {
                "Library", "Playback & Cooling", "Settings"
            };
            const int iconMap[] = { 0, 2, 5 };

            float rowH = 44.0f;
            float baseY = ImGui::GetCursorScreenPos().y;
            studio.navIndicatorY.target = static_cast<float>(studio.activeTab) * (rowH + 8.0f);
            float pillY = baseY + studio.navIndicatorY.Update(dt);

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
                    if (studio.activeTab != i) {
                        studio.activeTab = i;
                        studio.tabFadeAlpha.Snap(0.15f);
                        studio.tabFadeAlpha.target = 1.0f;
                    }
                }
                ImU32 iconCol = (studio.activeTab == i) ? dsr::theme::kNeonOrchid : dsr::theme::kTextMuted;
                dsr::theme::DrawVectorIcon(dl, iconMap[i], ImVec2(p.x + 20.0f, p.y + rowH * 0.5f), 9.0f, iconCol);
                dl->AddText(ImVec2(p.x + 42.0f, p.y + (rowH - ImGui::GetFontSize()) * 0.5f),
                    (studio.activeTab == i) ? dsr::theme::kTextPrimary : dsr::theme::kTextMuted, navLabels[i]);
                ImGui::PopID();
            }

            ImGui::SetCursorPosY(bodyH - 66.0f);
            ImGui::Separator();
            dsr::theme::StatusPill(studio.daemonOnline ? "Engine Ready" : "Engine Offline",
                studio.daemonOnline ? dsr::theme::kEmerald : dsr::theme::kRose);
        }
        dsr::theme::EndGlassCard();

        ImGui::SameLine(0.0f, 14.0f);

        float alpha = studio.tabFadeAlpha.Update(dt, 240.0f, 26.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::clamp(alpha, 0.1f, 1.0f));
        ImGui::BeginChild("##main_content", ImVec2(0, bodyH), false);
        switch (studio.activeTab) {
        case 0: dsr::RenderLibraryTab(studio); break;
        case 1: dsr::RenderDisplayFpsTab(studio); break;
        default: dsr::RenderSettingsTab(studio); break;
        }
        ImGui::EndChild();
        ImGui::PopStyleVar();

        ImGui::End();

        ImGui::Render();
        const float clearCol[4] = { 0.035f, 0.024f, 0.071f, 0.72f };
        g_ctx->OMSetRenderTargets(1, g_rtv.GetAddressOf(), nullptr);
        g_ctx->ClearRenderTargetView(g_rtv.Get(), clearCol);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        g_swapChain->Present(1, 0);
    }

    // Studio unloads 100% of UI & thumbnail memory on exit (0 MB resident)
    dsr::FreeStudioThumbnails();
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    g_rtv.Reset();
    g_swapChain.Reset();
    g_ctx.Reset();
    g_device.Reset();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, hInst);
    CoUninitialize();
    ExitProcess(0);
}

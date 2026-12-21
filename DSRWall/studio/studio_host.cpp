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

    RECT workArea{ 0, 0, 1280, 800 };
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);
    HDC screenDc = GetDC(nullptr);
    int sysDpi = screenDc ? GetDeviceCaps(screenDc, LOGPIXELSX) : 96;
    if (screenDc) ReleaseDC(nullptr, screenDc);

    int areaW = static_cast<int>(workArea.right - workArea.left);
    int areaH = static_cast<int>(workArea.bottom - workArea.top);
    int winW = (std::min)((std::max)(800, areaW - 48), MulDiv(1260, sysDpi, 96));
    int winH = (std::min)((std::max)(600, areaH - 40), MulDiv(880, sysDpi, 96));
    int winX = static_cast<int>(workArea.left) + (areaW - winW) / 2;
    int winY = static_cast<int>(workArea.top) + (areaH - winH) / 2;

    m_hwnd = CreateWindowExW(
        WS_EX_ACCEPTFILES,
        kStudioClassName,
        L"DSRWall Studio",
        WS_OVERLAPPEDWINDOW,
        winX, winY, winW, winH,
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
    float dpiScale = (std::max)(1.0f, static_cast<float>(dpi) / 96.0f);
    ImGui::GetStyle().ScaleAllSizes(dpiScale);
    ImGui_ImplWin32_Init(m_hwnd);
    ImGui_ImplDX11_Init(m_device.Get(), m_ctx.Get());

    m_previewer = std::make_unique<StudioScenePreviewer>();
    m_previewer->Initialize(m_device.Get(), m_ctx.Get());

    m_state = std::make_unique<StudioState>();
    m_state->d3dDevice = m_device.Get();
    m_state->previewer = m_previewer.get();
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
    if (m_previewer) {
        m_previewer->Shutdown();
        m_previewer.reset();
    }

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
    m_state->totalTimeSec = m_totalTime;

    ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->Pos);
    ImGui::SetNextWindowSize(vp->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::Begin("##DSRWallRoot", nullptr,
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();

    ImDrawList* bgDl = ImGui::GetWindowDrawList();
    theme::DrawAmbientLiquidOrbs(bgDl, vp->Pos, vp->Size, m_totalTime);

    // Sticky 3-Zone Top Navigation Bar (matching Liquid Glass SaaS Web Studio)
    const float uiScale = (std::max)(1.0f, ImGui::GetFontSize() / 16.5f);
    const float topBarH = 62.0f * uiScale;
    ImVec2 barMin = vp->Pos;
    ImVec2 barMax(vp->Pos.x + vp->Size.x, vp->Pos.y + topBarH);
    bgDl->AddRectFilled(barMin, barMax, IM_COL32(9, 6, 18, 228));
    bgDl->AddLine(ImVec2(barMin.x, barMax.y), ImVec2(barMax.x, barMax.y), IM_COL32(233, 213, 255, 34), 1.0f);

    float contentMaxW = (std::min)(vp->Size.x - 40.0f * uiScale, 1180.0f * uiScale);
    float sideMargin = (vp->Size.x - contentMaxW) * 0.5f;

    // Zone 1: Brand Wordmark
    ImGui::SetWindowFontScale(1.18f);
    float brandH = ImGui::GetTextLineHeight();
    ImGui::SetCursorScreenPos(ImVec2(vp->Pos.x + sideMargin, vp->Pos.y + (topBarH - brandH) * 0.5f));
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.96f, 0.94f, 1.0f, 1.0f));
    ImGui::TextUnformatted("DSRWall");
    ImGui::PopStyleColor();
    ImGui::SetWindowFontScale(1.0f);

    // Zone 2: Centered Single-Line Tabs with Purple Underline
    const char* tabLabels[] = { "Wallpapers", "Playback & Cooling", "Telemetry & Settings" };
    float tabWidths[3]{};
    float totalTabsW = 0.0f;
    for (int i = 0; i < 3; ++i) {
        tabWidths[i] = ImGui::CalcTextSize(tabLabels[i]).x + 28.0f * uiScale;
        totalTabsW += tabWidths[i];
    }
    float tabStartX = vp->Pos.x + (vp->Size.x - totalTabsW) * 0.5f;
    float tabH = 38.0f * uiScale;
    float tabTop = vp->Pos.y + (topBarH - tabH) * 0.5f;
    for (int i = 0; i < 3; ++i) {
        ImVec2 tp(tabStartX, tabTop);
        ImGui::SetCursorScreenPos(tp);
        ImGui::PushID(100 + i);
        bool isCur = (m_state->activeTab == i);
        if (ImGui::InvisibleButton("##top_tab", ImVec2(tabWidths[i], tabH))) {
            if (!isCur) {
                m_state->activeTab = i;
                m_state->tabFadeAlpha.Snap(0.25f);
                m_state->tabFadeAlpha.target = 1.0f;
            }
        }
        bool hovered = ImGui::IsItemHovered();
        ImU32 txtCol = isCur ? theme::kTextPrimary : (hovered ? theme::kTextPrimary : theme::kTextMuted);
        ImVec2 ts = ImGui::CalcTextSize(tabLabels[i]);
        bgDl->AddText(ImVec2(tp.x + (tabWidths[i] - ts.x) * 0.5f, tp.y + (tabH - ts.y) * 0.5f), txtCol, tabLabels[i]);
        if (isCur) {
            bgDl->AddRectFilled(
                ImVec2(tp.x + 10.0f * uiScale, barMax.y - 3.0f),
                ImVec2(tp.x + tabWidths[i] - 10.0f * uiScale, barMax.y),
                theme::kPurpleBright, 2.0f);
        }
        ImGui::PopID();
        tabStartX += tabWidths[i];
    }

    // Zone 3: Single Primary Action (+ Add MP4)
    float addBtnW = ImGui::CalcTextSize("+ Add MP4").x + 30.0f * uiScale;
    float addBtnH = ImGui::GetFrameHeight();
    ImGui::SetCursorScreenPos(ImVec2(vp->Pos.x + vp->Size.x - sideMargin - addBtnW, vp->Pos.y + (topBarH - addBtnH) * 0.5f));
    if (theme::GlassButton("+ Add MP4", ImVec2(addBtnW, addBtnH), true)) {
        OpenMediaFileDialog(*m_state);
    }

    // Main Centered Scroll Container
    float alpha = m_state->tabFadeAlpha.Update(dt, 240.0f, 26.0f);
    ImGui::SetCursorScreenPos(ImVec2(vp->Pos.x + sideMargin, vp->Pos.y + topBarH + 14.0f * uiScale));
    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, std::clamp(alpha, 0.1f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
    ImGui::BeginChild("##main_content", ImVec2(contentMaxW, vp->Size.y - topBarH - 20.0f * uiScale), ImGuiChildFlags_None);
    switch (m_state->activeTab) {
    case 0: RenderLibraryTab(*m_state); break;
    case 1: RenderDisplayFpsTab(*m_state); break;
    default: RenderSettingsTab(*m_state); break;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar();

    ImGui::End();

    ImGui::Render();
    const float clearCol[4] = { 0.035f, 0.024f, 0.071f, 0.94f };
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

#include "renderer.hpp"
#include "wallpaper_vs_bytes.h"
#include "wallpaper_ps_bytes.h"
#include <shobjidl.h>
#include <wincodec.h>
#include <psapi.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace fs = std::filesystem;

namespace dsr {

struct alignas(16) WallpaperCBData {
    float sourceSize[4];
    float outputSize[4];
    float panZoom[4];
    float colorParams[4];
    float toneParams[4];
    float fxParams[4];
    float audioParams[4];
    float spanParams[4];
    float clockParams[4];
    float clockLayout[4];
};

WallpaperRenderer::~WallpaperRenderer() {
    Shutdown();
}

bool WallpaperRenderer::Initialize(HWND hostHwnd, const RECT& virtualRect) {
    QueryPerformanceFrequency(&m_qpcFreq);
    QueryPerformanceCounter(&m_lastFrameQpc);

    m_highResTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!m_highResTimer) {
        m_highResTimer = CreateWaitableTimerW(nullptr, FALSE, nullptr);
    }

    UINT flags = D3D11_CREATE_DEVICE_VIDEO_SUPPORT | D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL chosen{};

    if (FAILED(D3D11CreateDevice(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
        levels, ARRAYSIZE(levels), D3D11_SDK_VERSION,
        &m_device, &chosen, &m_ctx))) {
        return false;
    }

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDev;
    if (SUCCEEDED(m_device.As(&dxgiDev))) {
        Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
        if (SUCCEEDED(dxgiDev->GetAdapter(&adapter))) {
            adapter.As(&m_adapter3);
        }
    }

    if (!CreateShaders()) return false;

    D3D11_BUFFER_DESC cbd{};
    cbd.ByteWidth = sizeof(WallpaperCBData);
    cbd.Usage = D3D11_USAGE_DYNAMIC;
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    cbd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateBuffer(&cbd, nullptr, &m_cb))) return false;

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    m_device->CreateSamplerState(&sd, &m_sampLinear);

    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    m_device->CreateSamplerState(&sd, &m_sampPoint);

    m_hostHwnd = hostHwnd;
    DSRConfig defCfg;
    RebuildMonitorTargets(hostHwnd, virtualRect, defCfg);
    m_deviceLost = false;
    return true;
}

void WallpaperRenderer::Shutdown() {
    for (auto& m : m_monitors) {
        if (m.waitableObject) CloseHandle(m.waitableObject);
        if (m.childHwnd) DestroyWindow(m.childHwnd);
    }
    m_monitors.clear();
    m_clock.SetEnabled(nullptr, false);
    m_sampPoint.Reset();
    m_sampLinear.Reset();
    m_cb.Reset();
    m_ps.Reset();
    m_vs.Reset();
    m_adapter3.Reset();
    m_ctx.Reset();
    m_device.Reset();
    if (m_highResTimer) {
        CloseHandle(m_highResTimer);
        m_highResTimer = nullptr;
    }
}

bool WallpaperRenderer::CreateShaders() {
    // Precompiled FXO bytecode embedded at build time via fxc.exe -> ZERO d3dcompiler_47.dll RAM!
    if (FAILED(m_device->CreateVertexShader(shaders::g_wallpaper_vs, sizeof(shaders::g_wallpaper_vs), nullptr, &m_vs))) {
        return false;
    }
    if (FAILED(m_device->CreatePixelShader(shaders::g_wallpaper_ps, sizeof(shaders::g_wallpaper_ps), nullptr, &m_ps))) {
        return false;
    }
    return true;
}

void WallpaperRenderer::ReloadShaders() {
    CreateShaders();
}

void WallpaperRenderer::ResolveOutputSize(const MonitorSurface& ms, const DisplaySettings& disp, uint32_t& outW, uint32_t& outH) const {
    switch (disp.resPreset) {
    case ResolutionPreset::UHD_4K: outW = 3840; outH = 2160; break;
    case ResolutionPreset::QHD_1440: outW = 2560; outH = 1440; break;
    case ResolutionPreset::FHD_1080: outW = 1920; outH = 1080; break;
    case ResolutionPreset::HD_720: outW = 1280; outH = 720; break;
    case ResolutionPreset::Custom:
        outW = (std::clamp)(disp.customWidth, 640u, 7680u);
        outH = (std::clamp)(disp.customHeight, 360u, 4320u);
        break;
    case ResolutionPreset::NativeMax:
    default:
        outW = ms.nativeWidth;
        outH = ms.nativeHeight;
        break;
    }
}

namespace {
void EnsurePaneClassRegistered(HINSTANCE hInst) {
    static bool registered = false;
    if (registered) return;
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = hInst;
    wc.lpszClassName = L"DSRWallMonitorPaneClass";
    wc.hbrBackground = nullptr;
    RegisterClassExW(&wc);
    registered = true;
}
} // namespace

bool WallpaperRenderer::CreateSwapChainForMonitor(MonitorSurface& ms, HWND hostHwnd, const RECT& virtualRect, const DisplaySettings& disp) {
    HWND targetHwnd = hostHwnd;
    if (m_monitors.size() > 1) {
        if (!ms.childHwnd) {
            HINSTANCE hInst = GetModuleHandleW(nullptr);
            EnsurePaneClassRegistered(hInst);
            int relX = ms.desktopRect.left - virtualRect.left;
            int relY = ms.desktopRect.top - virtualRect.top;
            int w = ms.desktopRect.right - ms.desktopRect.left;
            int h = ms.desktopRect.bottom - ms.desktopRect.top;

            ms.childHwnd = CreateWindowExW(
                WS_EX_NOACTIVATE | WS_EX_TRANSPARENT,
                L"DSRWallMonitorPaneClass", L"",
                WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                relX, relY, w, h,
                hostHwnd, nullptr, hInst, nullptr);
        }
        targetHwnd = ms.childHwnd;
    } else {
        ms.childHwnd = nullptr;
        targetHwnd = hostHwnd;
    }
    if (!targetHwnd) return false;

    uint32_t targetW = ms.nativeWidth, targetH = ms.nativeHeight;
    ResolveOutputSize(ms, disp, targetW, targetH);
    ms.swapWidth = targetW;
    ms.swapHeight = targetH;

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgiDev;
    Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
    Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
    if (FAILED(m_device.As(&dxgiDev)) ||
        FAILED(dxgiDev->GetAdapter(&adapter)) ||
        FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = targetW;
    scd.Height = targetH;
    scd.Format = disp.hdr10Bit ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 2; // Minimal VRAM/RAM Flip-Model buffer depth
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    Microsoft::WRL::ComPtr<IDXGISwapChain1> sc1;
    HRESULT hr = factory->CreateSwapChainForHwnd(m_device.Get(), targetHwnd, &scd, nullptr, nullptr, &sc1);
    if (FAILED(hr) && disp.hdr10Bit) {
        scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        hr = factory->CreateSwapChainForHwnd(m_device.Get(), targetHwnd, &scd, nullptr, nullptr, &sc1);
    }
    if (FAILED(hr)) return false;

    factory->MakeWindowAssociation(targetHwnd, DXGI_MWA_NO_ALT_ENTER);

    if (FAILED(sc1.As(&ms.swapChain))) return false;
    ms.swapChain->SetMaximumFrameLatency(1);
    ms.waitableObject = ms.swapChain->GetFrameLatencyWaitableObject();

    Microsoft::WRL::ComPtr<ID3D11Texture2D> bb;
    if (FAILED(ms.swapChain->GetBuffer(0, IID_PPV_ARGS(&bb)))) return false;
    return SUCCEEDED(m_device->CreateRenderTargetView(bb.Get(), nullptr, &ms.backBufferRTV));
}

void WallpaperRenderer::EnsureScaledTarget(MonitorSurface& ms, uint32_t rw, uint32_t rh, DXGI_FORMAT fmt) {
    if (ms.renderWidth == rw && ms.renderHeight == rh && ms.scaledRTV) return;
    ms.scaledSRV.Reset();
    ms.scaledRTV.Reset();
    ms.scaledTex.Reset();
    ms.renderWidth = rw;
    ms.renderHeight = rh;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = rw;
    td.Height = rh;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

    if (SUCCEEDED(m_device->CreateTexture2D(&td, nullptr, &ms.scaledTex))) {
        m_device->CreateRenderTargetView(ms.scaledTex.Get(), nullptr, &ms.scaledRTV);
        m_device->CreateShaderResourceView(ms.scaledTex.Get(), nullptr, &ms.scaledSRV);
    }
}

namespace {
struct EnumMonCtx {
    std::vector<MonitorSurface>* list;
};

BOOL CALLBACK MonitorEnumProc(HMONITOR hMon, HDC, LPRECT, LPARAM lp) {
    auto* ctx = reinterpret_cast<EnumMonCtx*>(lp);
    MONITORINFOEXW mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(hMon, &mi)) return TRUE;

    MonitorSurface ms{};
    ms.index = static_cast<uint32_t>(ctx->list->size());
    ms.hMonitor = hMon;
    ms.desktopRect = mi.rcMonitor;

    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsW(mi.szDevice, ENUM_CURRENT_SETTINGS, &dm)) {
        ms.nativeWidth = dm.dmPelsWidth;
        ms.nativeHeight = dm.dmPelsHeight;
        ms.nativeRefreshHz = dm.dmDisplayFrequency > 0 ? dm.dmDisplayFrequency : 60;
    } else {
        ms.nativeWidth = static_cast<uint32_t>(mi.rcMonitor.right - mi.rcMonitor.left);
        ms.nativeHeight = static_cast<uint32_t>(mi.rcMonitor.bottom - mi.rcMonitor.top);
        ms.nativeRefreshHz = 60;
    }
    ctx->list->push_back(std::move(ms));
    return TRUE;
}
} // namespace

bool WallpaperRenderer::RebuildMonitorTargets(HWND hostHwnd, const RECT& virtualRect, const DSRConfig& cfg) {
    m_hostHwnd = hostHwnd;
    for (auto& m : m_monitors) {
        if (m.waitableObject) CloseHandle(m.waitableObject);
        if (m.childHwnd) DestroyWindow(m.childHwnd);
    }
    m_monitors.clear();

    EnumMonCtx ctx{ &m_monitors };
    EnumDisplayMonitors(nullptr, nullptr, MonitorEnumProc, reinterpret_cast<LPARAM>(&ctx));

    DisplaySettings disp;
    for (const auto& w : cfg.library) {
        if (w.id == cfg.activeWallpaperId) {
            disp = w.display;
            break;
        }
    }

    for (auto& ms : m_monitors) {
        CreateSwapChainForMonitor(ms, hostHwnd, virtualRect, disp);
    }
    return !m_monitors.empty();
}

bool WallpaperRenderer::RenderFrame(
    const DSRConfig& cfg,
    const WallpaperItem* activeItem,
    const std::vector<std::unique_ptr<MFZeroCopyDecoder>>& decoders,
    const EffectivePowerState& pwr,
    float audioEnergy,
    double dtSec) {

    if (m_monitors.empty() || !activeItem) return false;

    const bool isBuiltin = (activeItem->builtinSceneIndex >= 0);
    if (!isBuiltin && decoders.empty()) return false;

    const auto& vis = activeItem->visuals;
    const auto& disp = activeItem->display;

    m_shaderTimeSec += static_cast<float>(dtSec) * disp.playbackSpeed;
    if (m_shaderTimeSec > 36000.0f) m_shaderTimeSec -= 36000.0f;

    m_clock.SetEnabled(m_device.Get(), vis.clockOverlay);

    // Advance decoders once per frame only if not a built-in GPU scene
    std::vector<DecodedFrameView> views(decoders.size());
    if (!isBuiltin) {
        for (size_t i = 0; i < decoders.size(); ++i) {
            if (decoders[i] && decoders[i]->IsOpen()) {
                decoders[i]->Advance(dtSec, disp.playbackSpeed, views[i]);
            }
        }
    }

    if (!isBuiltin && cfg.frame1StaticSync && !views.empty() && m_lastSyncedPath != Utf8ToWide(activeItem->path)) {
        if (views[0].srvY || views[0].srvRGBA) {
            SyncFrame1ToWindowsWallpaper(views[0]);
            m_lastSyncedPath = Utf8ToWide(activeItem->path);
        }
    }

    // Parallax normalized cursor offset (Opt-in)
    float parallaxX = 0.0f, parallaxY = 0.0f;
    if (vis.parallaxEnabled) {
        POINT pt{};
        if (GetCursorPos(&pt)) {
            float vx = static_cast<float>(GetSystemMetrics(SM_XVIRTUALSCREEN));
            float vy = static_cast<float>(GetSystemMetrics(SM_YVIRTUALSCREEN));
            float vw = static_cast<float>((std::max)(GetSystemMetrics(SM_CXVIRTUALSCREEN), 1));
            float vh = static_cast<float>((std::max)(GetSystemMetrics(SM_CYVIRTUALSCREEN), 1));
            parallaxX = ((pt.x - vx) / vw - 0.5f) * vis.parallaxStrength;
            parallaxY = ((pt.y - vy) / vh - 0.5f) * vis.parallaxStrength;
        }
    }

    SYSTEMTIME st{};
    GetLocalTime(&st);

    float extraNightDim = 0.0f;
    if ((vis.autoDimNight && pwr.isNightHours) || (vis.autoDimDarkTheme && pwr.isWindowsDarkTheme)) {
        extraNightDim = vis.nightDimAmount;
    }

    for (size_t mIdx = 0; mIdx < m_monitors.size(); ++mIdx) {
        auto& ms = m_monitors[mIdx];
        if (!ms.swapChain || !ms.backBufferRTV) continue;

        // Dynamically resize swapchain if user changed resolution preset
        uint32_t desiredW = ms.nativeWidth, desiredH = ms.nativeHeight;
        ResolveOutputSize(ms, disp, desiredW, desiredH);
        if (desiredW != ms.swapWidth || desiredH != ms.swapHeight) {
            ms.backBufferRTV.Reset();
            ms.scaledSRV.Reset();
            ms.scaledRTV.Reset();
            ms.scaledTex.Reset();
            DXGI_FORMAT fmt = disp.hdr10Bit ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM;
            if (SUCCEEDED(ms.swapChain->ResizeBuffers(2, desiredW, desiredH, fmt, DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT))) {
                ms.swapWidth = desiredW;
                ms.swapHeight = desiredH;
                Microsoft::WRL::ComPtr<ID3D11Texture2D> bb;
                if (SUCCEEDED(ms.swapChain->GetBuffer(0, IID_PPV_ARGS(&bb)))) {
                    m_device->CreateRenderTargetView(bb.Get(), nullptr, &ms.backBufferRTV);
                }
            }
        }

        if (ms.waitableObject) {
            WaitForSingleObjectEx(ms.waitableObject, 16, TRUE);
        }

        DecodedFrameView fv{};
        if (!isBuiltin) {
            size_t decIdx = (cfg.multiMonitorMode == MultiMonitorMode::Independent && mIdx < decoders.size()) ? mIdx : 0;
            if (decIdx >= views.size()) continue;
            fv = views[decIdx];
            if (!fv.srvY && !fv.srvRGBA) continue;
        }

        float effScale = (std::clamp)(pwr.effectiveRenderScale, 0.5f, 1.5f);
        uint32_t rw = static_cast<uint32_t>((std::max)(320.0f, ms.swapWidth * effScale));
        uint32_t rh = static_cast<uint32_t>((std::max)(180.0f, ms.swapHeight * effScale));

        bool useScaledPass = (rw != ms.swapWidth || rh != ms.swapHeight);
        ID3D11RenderTargetView* targetRtv = ms.backBufferRTV.Get();
        if (useScaledPass) {
            DXGI_FORMAT fmt = disp.hdr10Bit ? DXGI_FORMAT_R10G10B10A2_UNORM : DXGI_FORMAT_B8G8R8A8_UNORM;
            EnsureScaledTarget(ms, rw, rh, fmt);
            if (ms.scaledRTV) targetRtv = ms.scaledRTV.Get();
        }

        D3D11_VIEWPORT vp{};
        vp.Width = static_cast<float>(useScaledPass ? rw : ms.swapWidth);
        vp.Height = static_cast<float>(useScaledPass ? rh : ms.swapHeight);
        vp.MaxDepth = 1.0f;

        WallpaperCBData cb{};
        cb.sourceSize[0] = isBuiltin ? vp.Width : static_cast<float>((std::max)(fv.width, 1u));
        cb.sourceSize[1] = isBuiltin ? vp.Height : static_cast<float>((std::max)(fv.height, 1u));
        cb.sourceSize[2] = 1.0f / cb.sourceSize[0];
        cb.sourceSize[3] = 1.0f / cb.sourceSize[1];

        cb.outputSize[0] = vp.Width;
        cb.outputSize[1] = vp.Height;
        cb.outputSize[2] = 1.0f / vp.Width;
        cb.outputSize[3] = 1.0f / vp.Height;

        cb.panZoom[0] = vis.panX;
        cb.panZoom[1] = vis.panY;
        cb.panZoom[2] = vis.zoom;
        cb.panZoom[3] = static_cast<float>(static_cast<int>(vis.fitMode));

        cb.colorParams[0] = vis.brightness + pwr.extraBrightnessOffset;
        cb.colorParams[1] = vis.contrast;
        cb.colorParams[2] = vis.saturation;
        cb.colorParams[3] = vis.hueShift * (3.14159265f / 180.0f);

        cb.toneParams[0] = vis.temperature;
        cb.toneParams[1] = vis.tint;
        cb.toneParams[2] = vis.vignette;
        cb.toneParams[3] = extraNightDim;

        cb.fxParams[0] = disp.casSharpness;
        cb.fxParams[1] = static_cast<float>(static_cast<int>(disp.scaleFilter));
        cb.fxParams[2] = parallaxX;
        cb.fxParams[3] = parallaxY;

        cb.audioParams[0] = audioEnergy;
        cb.audioParams[1] = vis.audioReactive ? vis.audioReactiveIntensity : 0.0f;
        cb.audioParams[2] = vis.readabilityZone ? vis.readabilityStrength : 0.0f;
        cb.audioParams[3] = isBuiltin ? 3.0f : (fv.isRGBA ? 1.0f : (fv.is10Bit ? 2.0f : 0.0f));

        float spanOff = 0.0f, spanScale = 1.0f;
        if (cfg.multiMonitorMode == MultiMonitorMode::Spanned && m_monitors.size() > 1) {
            spanScale = 1.0f / static_cast<float>(m_monitors.size());
            spanOff = static_cast<float>(mIdx) * spanScale;
        }
        cb.spanParams[0] = disp.hdr10Bit ? 1.0f : 0.0f;
        cb.spanParams[1] = (!isBuiltin && fv.is10Bit) ? 1.0f : 0.0f;
        cb.spanParams[2] = spanOff;
        cb.spanParams[3] = spanScale;

        cb.clockParams[0] = static_cast<float>(st.wHour);
        cb.clockParams[1] = static_cast<float>(st.wMinute);
        cb.clockParams[2] = static_cast<float>(pwr.batteryPercent);
        cb.clockParams[3] = vis.clockOverlay ? 1.0f : 0.0f;

        cb.clockLayout[0] = vis.clockOpacity;
        cb.clockLayout[1] = vp.Width / (std::max)(vp.Height, 1.0f);
        cb.clockLayout[2] = isBuiltin ? static_cast<float>(activeItem->builtinSceneIndex) : 0.0f;
        cb.clockLayout[3] = m_shaderTimeSec;

        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(m_ctx->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            memcpy(mapped.pData, &cb, sizeof(cb));
            m_ctx->Unmap(m_cb.Get(), 0);
        }

        m_ctx->OMSetRenderTargets(1, &targetRtv, nullptr);
        m_ctx->RSSetViewports(1, &vp);
        m_ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_ctx->VSSetShader(m_vs.Get(), nullptr, 0);
        m_ctx->PSSetShader(m_ps.Get(), nullptr, 0);
        m_ctx->PSSetConstantBuffers(0, 1, m_cb.GetAddressOf());

        ID3D11SamplerState* samps[2] = { m_sampLinear.Get(), m_sampPoint.Get() };
        m_ctx->PSSetSamplers(0, 2, samps);

        ID3D11ShaderResourceView* srvs[4] = {
            fv.srvY,
            fv.srvUV,
            fv.srvRGBA,
            m_clock.GetAtlasSRV()
        };
        m_ctx->PSSetShaderResources(0, 4, srvs);
        m_ctx->Draw(3, 0);

        if (useScaledPass && ms.scaledSRV) {
            // Blit scaled target to Flip-Discard backbuffer with CAS/Lanczos
            ID3D11RenderTargetView* bbRtv = ms.backBufferRTV.Get();
            D3D11_VIEWPORT bbVp{};
            bbVp.Width = static_cast<float>(ms.swapWidth);
            bbVp.Height = static_cast<float>(ms.swapHeight);
            bbVp.MaxDepth = 1.0f;

            cb.sourceSize[0] = static_cast<float>(rw);
            cb.sourceSize[1] = static_cast<float>(rh);
            cb.sourceSize[2] = 1.0f / cb.sourceSize[0];
            cb.sourceSize[3] = 1.0f / cb.sourceSize[1];
            cb.outputSize[0] = bbVp.Width;
            cb.outputSize[1] = bbVp.Height;
            cb.outputSize[2] = 1.0f / bbVp.Width;
            cb.outputSize[3] = 1.0f / bbVp.Height;
            cb.panZoom[0] = 0.0f; cb.panZoom[1] = 0.0f; cb.panZoom[2] = 1.0f; cb.panZoom[3] = 2.0f; // Stretch 1:1
            cb.colorParams[0] = 0.0f; cb.colorParams[1] = 1.0f; cb.colorParams[2] = 1.0f; cb.colorParams[3] = 0.0f;
            cb.toneParams[0] = 0.0f; cb.toneParams[1] = 0.0f; cb.toneParams[2] = 0.0f; cb.toneParams[3] = 0.0f;
            cb.audioParams[1] = 0.0f; cb.audioParams[2] = 0.0f; cb.audioParams[3] = 1.0f; // RGBA
            cb.spanParams[2] = 0.0f; cb.spanParams[3] = 1.0f;
            cb.clockParams[3] = 0.0f;

            if (SUCCEEDED(m_ctx->Map(m_cb.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                memcpy(mapped.pData, &cb, sizeof(cb));
                m_ctx->Unmap(m_cb.Get(), 0);
            }
            m_ctx->OMSetRenderTargets(1, &bbRtv, nullptr);
            m_ctx->RSSetViewports(1, &bbVp);
            ID3D11ShaderResourceView* blitSrvs[4] = { nullptr, nullptr, ms.scaledSRV.Get(), nullptr };
            m_ctx->PSSetShaderResources(0, 4, blitSrvs);
            m_ctx->Draw(3, 0);
        }

        // Unbind SRVs cleanly so D3D11VA texture surfaces can be recycled immediately
        ID3D11ShaderResourceView* nulls[4] = { nullptr, nullptr, nullptr, nullptr };
        m_ctx->PSSetShaderResources(0, 4, nulls);

        UINT syncInterval = disp.vsync ? 1 : 0;
        HRESULT hr = ms.swapChain->Present(syncInterval, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
            m_deviceLost = true;
            return false;
        }
    }

    ++m_totalFrames;
    float instMs = static_cast<float>(dtSec * 1000.0);
    m_lastFrameMs = m_lastFrameMs * 0.9f + instMs * 0.1f;
    if (m_lastFrameMs > 0.1f) {
        m_smoothedFps = 1000.0f / m_lastFrameMs;
    }
    return true;
}

void WallpaperRenderer::WaitForNextPacedTick(uint32_t targetFps) {
    uint32_t fps = (targetFps == 0) ? GetPrimaryRefreshHz() : (std::clamp)(targetFps, 2u, 240u);
    double targetSec = 1.0 / static_cast<double>(fps);

    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    double elapsed = static_cast<double>(now.QuadPart - m_lastFrameQpc.QuadPart) / static_cast<double>(m_qpcFreq.QuadPart);
    double remain = targetSec - elapsed;

    if (remain > 0.001 && m_highResTimer) {
        LARGE_INTEGER due{};
        due.QuadPart = -static_cast<LONGLONG>(remain * 10000000.0);
        SetWaitableTimer(m_highResTimer, &due, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(m_highResTimer, 600);
    }
    QueryPerformanceCounter(&m_lastFrameQpc);
}

void WallpaperRenderer::SyncFrame1ToWindowsWallpaper(const DecodedFrameView&) {
    if (m_monitors.empty() || !m_monitors[0].swapChain) return;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> bb;
    if (FAILED(m_monitors[0].swapChain->GetBuffer(0, IID_PPV_ARGS(&bb)))) return;

    D3D11_TEXTURE2D_DESC desc{};
    bb->GetDesc(&desc);
    if (desc.Format != DXGI_FORMAT_B8G8R8A8_UNORM) return; // Fast path for 8-bit sync

    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    if (FAILED(m_device->CreateTexture2D(&desc, nullptr, &staging))) return;
    m_ctx->CopyResource(staging.Get(), bb.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (SUCCEEDED(m_ctx->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) {
        std::wstring bmpPath = (fs::path(ResolveDataDirectory()) / L"frame1_sync.bmp").wstring();
        Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
        Microsoft::WRL::ComPtr<IWICStream> stream;
        Microsoft::WRL::ComPtr<IWICBitmapEncoder> enc;
        Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
        if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
            SUCCEEDED(wic->CreateStream(&stream)) &&
            SUCCEEDED(stream->InitializeFromFilename(bmpPath.c_str(), GENERIC_WRITE)) &&
            SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatBmp, nullptr, &enc)) &&
            SUCCEEDED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
            SUCCEEDED(enc->CreateNewFrame(&frame, nullptr)) &&
            SUCCEEDED(frame->Initialize(nullptr))) {
            frame->SetSize(desc.Width, desc.Height);
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            frame->SetPixelFormat(&fmt);
            frame->WritePixels(desc.Height, mapped.RowPitch, mapped.RowPitch * desc.Height, static_cast<BYTE*>(mapped.pData));
            frame->Commit();
            enc->Commit();

            Microsoft::WRL::ComPtr<IDesktopWallpaper> dw;
            if (SUCCEEDED(CoCreateInstance(CLSID_DesktopWallpaper, nullptr, CLSCTX_ALL, IID_PPV_ARGS(&dw)))) {
                dw->SetWallpaper(nullptr, bmpPath.c_str());
            }
        }
        m_ctx->Unmap(staging.Get(), 0);
    }
    // Immediate staging release + trim to avoid lingering RAM spike
    SetProcessWorkingSetSizeEx(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1), 0);
}

namespace {
struct DSR_PROCESS_MEMORY_COUNTERS_EX2 {
    DWORD cb;
    DWORD PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivateUsage;
    SIZE_T PrivateWorkingSetSize;
    ULONG64 PrivateCommitUsage;
};
} // namespace

void WallpaperRenderer::QueryMemoryTelemetry(TelemetrySnapshot& snap) {
    DSR_PROCESS_MEMORY_COUNTERS_EX2 pmc2{};
    pmc2.cb = sizeof(pmc2);
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc2), sizeof(pmc2))) {
        SIZE_T privWs = (pmc2.PrivateWorkingSetSize > 0) ? pmc2.PrivateWorkingSetSize : pmc2.WorkingSetSize;
        snap.daemonPrivateRamMB = static_cast<double>(privWs) / (1024.0 * 1024.0);
        snap.daemonWorkingSetMB = static_cast<double>(pmc2.WorkingSetSize) / (1024.0 * 1024.0);
    } else {
        PROCESS_MEMORY_COUNTERS_EX pmc{};
        pmc.cb = sizeof(pmc);
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
            snap.daemonPrivateRamMB = static_cast<double>(pmc.PrivateUsage) / (1024.0 * 1024.0);
            snap.daemonWorkingSetMB = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
        }
    }

    if (m_adapter3) {
        DXGI_QUERY_VIDEO_MEMORY_INFO localInfo{}, nonLocalInfo{};
        if (SUCCEEDED(m_adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &localInfo))) {
            snap.gpuDedicatedVramMB = static_cast<double>(localInfo.CurrentUsage) / (1024.0 * 1024.0);
        }
        if (SUCCEEDED(m_adapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL, &nonLocalInfo))) {
            snap.gpuSharedVramMB = static_cast<double>(nonLocalInfo.CurrentUsage) / (1024.0 * 1024.0);
        }
    }

    snap.currentFps = m_smoothedFps;
    snap.frameTimeMs = m_lastFrameMs;
    snap.totalFrames = m_totalFrames;
    snap.droppedFrames = m_droppedFrames;
    snap.monitorCount = static_cast<uint32_t>(m_monitors.size());
    if (!m_monitors.empty()) {
        snap.outputWidth = m_monitors[0].swapWidth;
        snap.outputHeight = m_monitors[0].swapHeight;
    }
}

} // namespace dsr

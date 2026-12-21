#pragma once
#include <d3d11.h>
#include <dxgi1_5.h>
#include <wrl/client.h>
#include <memory>
#include <vector>
#include "../common/config.hpp"
#include "../common/telemetry.hpp"
#include "mf_decoder.hpp"
#include "overlay_clock.hpp"
#include "power_manager.hpp"

namespace dsr {

struct MonitorSurface {
    uint32_t index = 0;
    HMONITOR hMonitor = nullptr;
    RECT desktopRect{};
    uint32_t nativeWidth = 1920;
    uint32_t nativeHeight = 1080;
    uint32_t nativeRefreshHz = 60;

    uint32_t swapWidth = 1920;
    uint32_t swapHeight = 1080;
    uint32_t renderWidth = 1920;
    uint32_t renderHeight = 1080;

    HWND childHwnd = nullptr;
    Microsoft::WRL::ComPtr<IDXGISwapChain2> swapChain;
    HANDLE waitableObject = nullptr;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> backBufferRTV;

    // Optional scaled intermediate RT when renderScale != 1.0
    Microsoft::WRL::ComPtr<ID3D11Texture2D> scaledTex;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> scaledRTV;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> scaledSRV;
};

class WallpaperRenderer {
public:
    ~WallpaperRenderer();

    bool Initialize(HWND hostHwnd, const RECT& virtualRect);
    void Shutdown();

    bool RebuildMonitorTargets(HWND hostHwnd, const RECT& virtualRect, const DSRConfig& cfg);
    void ReloadShaders();

    bool RenderFrame(
        const DSRConfig& cfg,
        const WallpaperItem* activeItem,
        const std::vector<std::unique_ptr<MFZeroCopyDecoder>>& decoders,
        const EffectivePowerState& pwr,
        float audioEnergy,
        double dtSec);

    void SyncFrame1ToWindowsWallpaper(const DecodedFrameView& frame);
    void QueryMemoryTelemetry(TelemetrySnapshot& snap);

    ID3D11Device* GetDevice() const { return m_device.Get(); }
    uint32_t GetMonitorCount() const { return static_cast<uint32_t>(m_monitors.size()); }
    uint32_t GetPrimaryRefreshHz() const { return m_monitors.empty() ? 60 : m_monitors[0].nativeRefreshHz; }
    bool NeedsDeviceReset() const { return m_deviceLost; }

    void WaitForNextPacedTick(uint32_t targetFps);

private:
    bool CreateShaders();
    bool CreateSwapChainForMonitor(MonitorSurface& ms, HWND hostHwnd, const RECT& virtualRect, const DisplaySettings& disp);
    void EnsureScaledTarget(MonitorSurface& ms, uint32_t rw, uint32_t rh, DXGI_FORMAT fmt);
    void ResolveOutputSize(const MonitorSurface& ms, const DisplaySettings& disp, uint32_t& outW, uint32_t& outH) const;

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_ctx;
    Microsoft::WRL::ComPtr<IDXGIAdapter3> m_adapter3;

    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_cb;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampLinear;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampPoint;

    OverlayClock m_clock;
    std::vector<MonitorSurface> m_monitors;
    HWND m_hostHwnd = nullptr;
    HANDLE m_highResTimer = nullptr;
    LARGE_INTEGER m_qpcFreq{};
    LARGE_INTEGER m_lastFrameQpc{};

    bool m_deviceLost = false;
    uint64_t m_totalFrames = 0;
    uint64_t m_droppedFrames = 0;
    float m_smoothedFps = 60.0f;
    float m_lastFrameMs = 16.6f;
    float m_shaderTimeSec = 0.0f;
    std::wstring m_lastSyncedPath;
};

} // namespace dsr

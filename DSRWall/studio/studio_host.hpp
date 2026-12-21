#pragma once
#include <windows.h>
#include <d3d11.h>
#include <wrl/client.h>
#include <functional>
#include <memory>
#include "../common/config.hpp"
#include "../common/telemetry.hpp"
#include "glass_theme.hpp"

namespace dsr {

class StudioHost {
public:
    struct Callbacks {
        std::function<void(const DSRConfig&)> onApplyConfig;
        std::function<void()> onNextWallpaper;
        std::function<void()> onTrimMemory;
    };

    ~StudioHost();

    bool Open(HINSTANCE hInst, const DSRConfig& cfg, const Callbacks& cb);
    void Shutdown();

    bool IsOpen() const { return m_isOpen; }
    bool CloseRequested() const { return m_closeRequested; }
    bool IsMinimized() const { return m_hwnd ? (IsIconic(m_hwnd) != FALSE) : false; }

    void SyncConfigFromEngine(const DSRConfig& cfg);
    void RenderFrame(const TelemetrySnapshot& telemetry);

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    LRESULT HandleMessage(UINT msg, WPARAM wp, LPARAM lp);

    bool CreateDeviceD3D(HWND hwnd);
    void CreateRenderTarget();
    void ApplyDwmLiquidGlass(HWND hwnd);

    HINSTANCE m_hInst = nullptr;
    HWND m_hwnd = nullptr;
    bool m_isOpen = false;
    bool m_closeRequested = false;

    Microsoft::WRL::ComPtr<ID3D11Device> m_device;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> m_ctx;
    Microsoft::WRL::ComPtr<IDXGISwapChain> m_swapChain;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv;

    std::unique_ptr<StudioScenePreviewer> m_previewer;
    std::unique_ptr<StudioState> m_state;
    float m_totalTime = 0.0f;
};

} // namespace dsr

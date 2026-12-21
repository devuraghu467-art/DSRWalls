#pragma once
#include <d3d11.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <cstdint>
#include <string>
#include <vector>
#include "../common/config.hpp"

namespace dsr {

struct DecodedFrameView {
    ID3D11ShaderResourceView* srvY = nullptr;
    ID3D11ShaderResourceView* srvUV = nullptr;
    ID3D11ShaderResourceView* srvRGBA = nullptr;
    uint32_t width = 0;
    uint32_t height = 0;
    bool isRGBA = false;
    bool is10Bit = false;
    uint64_t ptsMs = 0;
};

class MFZeroCopyDecoder {
public:
    ~MFZeroCopyDecoder();

    bool Initialize(ID3D11Device* device);
    void Shutdown();

    bool OpenMedia(const std::wstring& path, uint64_t trimStartMs, uint64_t trimEndMs, LoopMode loopMode);
    void CloseMedia();

    // Advances playback according to dtSec * speed; returns true if a new GPU frame is ready
    bool Advance(double dtSec, float speed, DecodedFrameView& outView);
    bool SeekMs(uint64_t ms);

    void SetTrim(uint64_t startMs, uint64_t endMs, LoopMode mode);

    bool IsOpen() const { return m_isOpen; }
    bool IsStaticImage() const { return m_isImage; }
    bool IsHardwareDecoded() const { return m_hardwareDecode; }
    uint32_t GetSourceWidth() const { return m_srcWidth; }
    uint32_t GetSourceHeight() const { return m_srcHeight; }
    float GetSourceFps() const { return m_srcFps; }
    uint32_t GetBitrateKbps() const { return m_bitrateKbps; }
    uint64_t GetDurationMs() const { return m_durationMs; }
    uint64_t GetPositionMs() const { return m_currentPosMs; }
    std::string GetCodecName() const { return m_codecName; }
    std::wstring GetCurrentPath() const { return m_currentPath; }

private:
    struct SrvCacheEntry {
        ID3D11Texture2D* texPtr = nullptr;
        UINT subresource = 0;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srvY;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srvUV;
    };

    bool OpenVideoMF(const std::wstring& path);
    bool OpenVideoMFInternal(const std::wstring& path, bool enableVideoProcessing);
    bool OpenImageWIC(const std::wstring& path);
    bool ReadNextVideoSample(DecodedFrameView& outView);
    bool GetOrCreateNV12SRVs(ID3D11Texture2D* tex, UINT subIdx, DecodedFrameView& outView);
    bool EnsureGpuCopyTextures(uint32_t w, uint32_t h, DXGI_FORMAT fmt);
    bool UploadCpuBuffer(IMFMediaBuffer* buf, DecodedFrameView& outView);
    bool EnsureCpuUploadTextures(uint32_t w, uint32_t h);
    void RefreshCurrentMediaType();
    void InspectHardwareMFT();

    ID3D11Device* m_device = nullptr;
    UINT m_resetToken = 0;
    bool m_mfStarted = false;
    Microsoft::WRL::ComPtr<IMFDXGIDeviceManager> m_dxgiManager;
    Microsoft::WRL::ComPtr<IMFSourceReader> m_reader;
    Microsoft::WRL::ComPtr<IMFSample> m_activeSample;

    // Minimal fixed-size SRV pool (max 6 D3D11VA surface slices when directly bindable)
    std::vector<SrvCacheEntry> m_srvPool;

    // Single reusable GPU-only Texture2D (ArraySize=1, BIND_SHADER_RESOURCE) for D3D11VA decoder arrays
    // (100% GPU-to-GPU CopySubresourceRegion, 0 CPU bytes copied, works with Texture2D HLSL slots)
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_gpuCopyTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_gpuCopySrvY;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_gpuCopySrvUV;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_gpuCopySrvRGBA;
    uint32_t m_gpuCopyW = 0;
    uint32_t m_gpuCopyH = 0;
    DXGI_FORMAT m_gpuCopyFmt = DXGI_FORMAT_UNKNOWN;

    // Reusable dynamic textures for software MFT / CPU buffer fallback (when IMFDXGIBuffer is absent)
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_cpuTexY;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_cpuSrvY;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_cpuTexUV;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_cpuSrvUV;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_cpuTexRGBA;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_cpuSrvRGBA;
    uint32_t m_cpuTexW = 0;
    uint32_t m_cpuTexH = 0;
    DecodedFrameView m_cachedView{};

    // Static / animated WIC image fallback (single GPU texture)
    Microsoft::WRL::ComPtr<ID3D11Texture2D> m_imageTex;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_imageSrv;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> m_gifDecoder;
    uint32_t m_gifFrameCount = 0;
    uint32_t m_gifFrameIdx = 0;
    double m_gifAccumSec = 0.0;
    double m_gifFrameDelaySec = 0.05;

    std::wstring m_currentPath;
    bool m_isOpen = false;
    bool m_isImage = false;
    bool m_isP010 = false;
    bool m_isRGB32Fallback = false;
    bool m_hardwareDecode = true;
    std::string m_codecName = "Idle";

    uint32_t m_srcWidth = 0;
    uint32_t m_srcHeight = 0;
    float m_srcFps = 30.0f;
    uint32_t m_bitrateKbps = 0;
    uint64_t m_durationMs = 0;
    uint64_t m_currentPosMs = 0;
    double m_playbackClockMs = 0.0;
    double m_nextSamplePtsMs = -1.0;

    uint64_t m_trimStartMs = 0;
    uint64_t m_trimEndMs = 0;
    LoopMode m_loopMode = LoopMode::Seamless;
    bool m_pingPongReverse = false;
    double m_reverseStepAccumMs = 0.0;
};

} // namespace dsr

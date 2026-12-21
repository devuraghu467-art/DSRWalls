#include "mf_decoder.hpp"
#include <d3d10.h>
#include <mferror.h>
#include <propvarutil.h>
#include <shlwapi.h>
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cwctype>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

namespace dsr {

namespace {
std::wstring GetLowerExt(const std::wstring& path) {
    const wchar_t* ext = PathFindExtensionW(path.c_str());
    if (!ext) return {};
    std::wstring out(ext);
    for (wchar_t& c : out) c = static_cast<wchar_t>(std::towlower(c));
    return out;
}

bool IsImageExt(const std::wstring& ext) {
    return ext == L".png" || ext == L".jpg" || ext == L".jpeg" ||
           ext == L".bmp" || ext == L".webp" || ext == L".gif";
}
} // namespace

MFZeroCopyDecoder::~MFZeroCopyDecoder() {
    Shutdown();
}

bool MFZeroCopyDecoder::Initialize(ID3D11Device* device) {
    m_device = device;
    if (!m_device) return false;

    Microsoft::WRL::ComPtr<ID3D10Multithread> mt;
    if (SUCCEEDED(m_device->QueryInterface(IID_PPV_ARGS(&mt)))) {
        mt->SetMultithreadProtected(TRUE);
    }

    if (!m_mfStarted) {
        if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET))) {
            return false;
        }
        m_mfStarted = true;
    }

    if (!m_dxgiManager) {
        if (FAILED(MFCreateDXGIDeviceManager(&m_resetToken, &m_dxgiManager))) {
            return false;
        }
    }
    if (FAILED(m_dxgiManager->ResetDevice(m_device, m_resetToken))) {
        return false;
    }
    return true;
}

void MFZeroCopyDecoder::Shutdown() {
    CloseMedia();
    m_dxgiManager.Reset();
    if (m_mfStarted) {
        MFShutdown();
        m_mfStarted = false;
    }
    m_device = nullptr;
}

void MFZeroCopyDecoder::CloseMedia() {
    m_activeSample.Reset();
    m_srvPool.clear();
    m_reader.Reset();
    m_imageSrv.Reset();
    m_imageTex.Reset();
    m_gifDecoder.Reset();

    m_gpuCopySrvRGBA.Reset();
    m_gpuCopySrvUV.Reset();
    m_gpuCopySrvY.Reset();
    m_gpuCopyTex.Reset();
    m_gpuCopyW = 0;
    m_gpuCopyH = 0;
    m_gpuCopyFmt = DXGI_FORMAT_UNKNOWN;

    m_cpuSrvY.Reset();
    m_cpuTexY.Reset();
    m_cpuSrvUV.Reset();
    m_cpuTexUV.Reset();
    m_cpuSrvRGBA.Reset();
    m_cpuTexRGBA.Reset();
    m_cpuTexW = 0;
    m_cpuTexH = 0;
    m_cachedView = DecodedFrameView{};

    m_isOpen = false;
    m_isImage = false;
    m_isP010 = false;
    m_isRGB32Fallback = false;
    m_gifFrameCount = 0;
    m_gifFrameIdx = 0;
    m_currentPosMs = 0;
    m_playbackClockMs = 0.0;
    m_nextSamplePtsMs = -1.0;
    m_pingPongReverse = false;
    m_codecName = "Idle";
}

void MFZeroCopyDecoder::SetTrim(uint64_t startMs, uint64_t endMs, LoopMode mode) {
    m_trimStartMs = startMs;
    m_trimEndMs = endMs;
    m_loopMode = mode;
}

bool MFZeroCopyDecoder::OpenMedia(const std::wstring& path, uint64_t trimStartMs, uint64_t trimEndMs, LoopMode loopMode) {
    CloseMedia();
    m_currentPath = path;
    m_trimStartMs = trimStartMs;
    m_trimEndMs = trimEndMs;
    m_loopMode = loopMode;

    std::wstring ext = GetLowerExt(path);
    if (IsImageExt(ext)) {
        m_isOpen = OpenImageWIC(path);
    } else {
        m_isOpen = OpenVideoMF(path);
    }
    return m_isOpen;
}

bool MFZeroCopyDecoder::OpenImageWIC(const std::wstring& path) {
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        return false;
    }

    if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &m_gifDecoder))) {
        return false;
    }

    m_gifDecoder->GetFrameCount(&m_gifFrameCount);
    if (m_gifFrameCount == 0) return false;

    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(m_gifDecoder->GetFrame(0, &frame))) return false;

    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (w == 0 || h == 0) return false;

    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic->CreateFormatConverter(&conv))) return false;
    if (FAILED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        return false;
    }

    std::vector<uint8_t> pixels(static_cast<size_t>(w) * h * 4);
    if (FAILED(conv->CopyPixels(nullptr, w * 4, static_cast<UINT>(pixels.size()), pixels.data()))) {
        return false;
    }

    D3D11_TEXTURE2D_DESC td{};
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    D3D11_SUBRESOURCE_DATA init{};
    init.pSysMem = pixels.data();
    init.SysMemPitch = w * 4;

    if (FAILED(m_device->CreateTexture2D(&td, &init, &m_imageTex))) return false;
    if (FAILED(m_device->CreateShaderResourceView(m_imageTex.Get(), nullptr, &m_imageSrv))) return false;

    m_isImage = true;
    m_srcWidth = w;
    m_srcHeight = h;
    m_srcFps = (m_gifFrameCount > 1) ? 20.0f : 1.0f;
    m_hardwareDecode = true;
    m_codecName = (m_gifFrameCount > 1) ? "Animated Image" : "Static GPU Image";
    m_durationMs = (m_gifFrameCount > 1) ? m_gifFrameCount * 50ULL : 0;

    if (m_gifFrameCount <= 1) {
        m_gifDecoder.Reset(); // Free decoder immediately for static wallpapers!
    }
    return true;
}

void MFZeroCopyDecoder::InspectHardwareMFT() {
    m_hardwareDecode = false;
    std::string detectedCodec = "Video";

    Microsoft::WRL::ComPtr<IMFMediaType> nativeType;
    if (SUCCEEDED(m_reader->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &nativeType))) {
        GUID sub = GUID_NULL;
        nativeType->GetGUID(MF_MT_SUBTYPE, &sub);
        if (sub == MFVideoFormat_H264) detectedCodec = "H.264";
        else if (sub == MFVideoFormat_HEVC) detectedCodec = "HEVC";
        else if (sub == MFVideoFormat_AV1) detectedCodec = "AV1";
        else if (sub == MFVideoFormat_VP90) detectedCodec = "VP9";
        else if (sub == MFVideoFormat_VP80) detectedCodec = "VP8";
    }

    Microsoft::WRL::ComPtr<IMFSourceReaderEx> readerEx;
    if (SUCCEEDED(m_reader.As(&readerEx))) {
        for (DWORD idx = 0; idx < 8; ++idx) {
            GUID cat = GUID_NULL;
            Microsoft::WRL::ComPtr<IMFTransform> mft;
            if (FAILED(readerEx->GetTransformForStream((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, idx, &cat, &mft))) {
                break;
            }
            if (mft) {
                Microsoft::WRL::ComPtr<IMFAttributes> attrs;
                if (SUCCEEDED(mft->GetAttributes(&attrs))) {
                    UINT32 d3d11Aware = 0;
                    UINT32 hwLen = 0;
                    attrs->GetUINT32(MF_SA_D3D11_AWARE, &d3d11Aware);
                    if (d3d11Aware || SUCCEEDED(attrs->GetStringLength(MFT_ENUM_HARDWARE_URL_Attribute, &hwLen))) {
                        m_hardwareDecode = true;
                        break;
                    }
                }
            }
        }
    }

    m_codecName = detectedCodec + (m_hardwareDecode ? " (D3D11VA)" : " (SW FALLBACK)");
}

void MFZeroCopyDecoder::RefreshCurrentMediaType() {
    if (!m_reader) return;
    Microsoft::WRL::ComPtr<IMFMediaType> curType;
    if (FAILED(m_reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &curType)) || !curType) {
        return;
    }

    GUID sub = GUID_NULL;
    if (SUCCEEDED(curType->GetGUID(MF_MT_SUBTYPE, &sub))) {
        m_isP010 = (sub == MFVideoFormat_P010);
        m_isRGB32Fallback = (sub == MFVideoFormat_RGB32 || sub == MFVideoFormat_ARGB32);
    }

    UINT32 w = 0, h = 0, num = 30, den = 1, br = 0;
    MFGetAttributeSize(curType.Get(), MF_MT_FRAME_SIZE, &w, &h);
    MFVideoArea area{};
    UINT32 cbArea = 0;
    if (SUCCEEDED(curType->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, reinterpret_cast<UINT8*>(&area), sizeof(area), &cbArea)) &&
        cbArea == sizeof(area) && area.Area.cx > 0 && area.Area.cy > 0) {
        w = static_cast<UINT32>(area.Area.cx);
        h = static_cast<UINT32>(area.Area.cy);
    }
    MFGetAttributeRatio(curType.Get(), MF_MT_FRAME_RATE, &num, &den);
    curType->GetUINT32(MF_MT_AVG_BITRATE, &br);

    if (w > 0 && h > 0) {
        m_srcWidth = w;
        m_srcHeight = h;
    }
    m_srcFps = (den > 0 && num > 0) ? static_cast<float>(num) / static_cast<float>(den) : 30.0f;
    if (br > 0) m_bitrateKbps = br / 1000;
}

bool MFZeroCopyDecoder::OpenVideoMF(const std::wstring& path) {
    if (OpenVideoMFInternal(path, false)) {
        return true;
    }
    // Clean fallback if GPU D3D11VA surface/format wasn't shader-samplable on this driver/codec
    CloseMedia();
    m_currentPath = path;
    return OpenVideoMFInternal(path, true);
}

bool MFZeroCopyDecoder::OpenVideoMFInternal(const std::wstring& path, bool enableVideoProcessing) {
    Microsoft::WRL::ComPtr<IMFAttributes> attrs;
    if (FAILED(MFCreateAttributes(&attrs, 6))) return false;

    if (!enableVideoProcessing && m_dxgiManager) {
        attrs->SetUnknown(MF_SOURCE_READER_D3D_MANAGER, m_dxgiManager.Get());
        attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
        attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, FALSE);
        attrs->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, FALSE);
    } else {
        attrs->SetUINT32(MF_READWRITE_ENABLE_HARDWARE_TRANSFORMS, TRUE);
        attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);
    }

    if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.Get(), &m_reader))) {
        return false;
    }

    // Select video stream only for minimum memory footprint
    m_reader->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
    m_reader->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, TRUE);

    GUID targetSub = MFVideoFormat_NV12;
    if (enableVideoProcessing) {
        targetSub = MFVideoFormat_RGB32;
        m_isP010 = false;
        m_isRGB32Fallback = true;
    } else {
        Microsoft::WRL::ComPtr<IMFMediaType> nativeType;
        if (SUCCEEDED(m_reader->GetNativeMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &nativeType))) {
            GUID sub = GUID_NULL;
            nativeType->GetGUID(MF_MT_SUBTYPE, &sub);
            if (sub == MFVideoFormat_P010) {
                targetSub = MFVideoFormat_P010;
                m_isP010 = true;
            }
        }
    }

    Microsoft::WRL::ComPtr<IMFMediaType> outType;
    MFCreateMediaType(&outType);
    outType->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    outType->SetGUID(MF_MT_SUBTYPE, targetSub);

    if (FAILED(m_reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, outType.Get()))) {
        m_isP010 = false;
        m_isRGB32Fallback = false;
        outType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_NV12);
        if (FAILED(m_reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, outType.Get()))) {
            outType->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
            if (FAILED(m_reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, outType.Get()))) {
                return false;
            }
            m_isRGB32Fallback = true;
        }
    }

    RefreshCurrentMediaType();

    PROPVARIANT var;
    PropVariantInit(&var);
    if (SUCCEEDED(m_reader->GetPresentationAttribute((DWORD)MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &var))) {
        if (var.vt == VT_UI8) {
            m_durationMs = var.uhVal.QuadPart / 10000ULL;
        }
        PropVariantClear(&var);
    }

    InspectHardwareMFT();

    if (m_trimStartMs > 0) {
        SeekMs(m_trimStartMs);
    } else {
        m_playbackClockMs = 0.0;
    }

    DecodedFrameView firstFrame{};
    if (!ReadNextVideoSample(firstFrame) || (!firstFrame.srvY && !firstFrame.srvRGBA)) {
        return false;
    }
    return true;
}

bool MFZeroCopyDecoder::SeekMs(uint64_t ms) {
    if (!m_reader || m_isImage) return false;
    PROPVARIANT pos;
    PropVariantInit(&pos);
    pos.vt = VT_I8;
    pos.hVal.QuadPart = static_cast<LONGLONG>(ms) * 10000LL;
    HRESULT hr = m_reader->SetCurrentPosition(GUID_NULL, pos);
    PropVariantClear(&pos);
    if (SUCCEEDED(hr)) {
        m_currentPosMs = ms;
        m_playbackClockMs = static_cast<double>(ms);
        m_nextSamplePtsMs = -1.0;
        return true;
    }
    return false;
}

bool MFZeroCopyDecoder::EnsureGpuCopyTextures(uint32_t w, uint32_t h, DXGI_FORMAT fmt) {
    if (!m_device || w == 0 || h == 0) return false;
    if (m_gpuCopyTex && m_gpuCopyW == w && m_gpuCopyH == h && m_gpuCopyFmt == fmt) {
        if ((fmt == DXGI_FORMAT_B8G8R8A8_UNORM || fmt == DXGI_FORMAT_R8G8B8A8_UNORM) && m_gpuCopySrvRGBA) return true;
        if (m_gpuCopySrvY && m_gpuCopySrvUV) return true;
    }

    m_gpuCopySrvRGBA.Reset();
    m_gpuCopySrvUV.Reset();
    m_gpuCopySrvY.Reset();
    m_gpuCopyTex.Reset();
    m_gpuCopyW = w;
    m_gpuCopyH = h;
    m_gpuCopyFmt = fmt;

    D3D11_TEXTURE2D_DESC td{};
    td.Width = w;
    td.Height = h;
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

    if (FAILED(m_device->CreateTexture2D(&td, nullptr, &m_gpuCopyTex))) {
        return false;
    }

    if (fmt == DXGI_FORMAT_B8G8R8A8_UNORM || fmt == DXGI_FORMAT_R8G8B8A8_UNORM) {
        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = fmt;
        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        sd.Texture2D.MipLevels = 1;
        return SUCCEEDED(m_device->CreateShaderResourceView(m_gpuCopyTex.Get(), &sd, &m_gpuCopySrvRGBA));
    }

    bool p010 = (fmt == DXGI_FORMAT_P010);
    D3D11_SHADER_RESOURCE_VIEW_DESC yDesc{};
    yDesc.Format = p010 ? DXGI_FORMAT_R16_UNORM : DXGI_FORMAT_R8_UNORM;
    yDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    yDesc.Texture2D.MipLevels = 1;
    if (FAILED(m_device->CreateShaderResourceView(m_gpuCopyTex.Get(), &yDesc, &m_gpuCopySrvY))) {
        return false;
    }

    D3D11_SHADER_RESOURCE_VIEW_DESC uvDesc{};
    uvDesc.Format = p010 ? DXGI_FORMAT_R16G16_UNORM : DXGI_FORMAT_R8G8_UNORM;
    uvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    uvDesc.Texture2D.MipLevels = 1;
    return SUCCEEDED(m_device->CreateShaderResourceView(m_gpuCopyTex.Get(), &uvDesc, &m_gpuCopySrvUV));
}

bool MFZeroCopyDecoder::GetOrCreateNV12SRVs(ID3D11Texture2D* tex, UINT subIdx, DecodedFrameView& outView) {
    if (!tex || !m_device) return false;

    D3D11_TEXTURE2D_DESC td{};
    tex->GetDesc(&td);

    // Fast path: bind directly ONLY when driver allocated single-slice shader-samplable Texture2D
    if ((td.BindFlags & D3D11_BIND_SHADER_RESOURCE) != 0 && td.ArraySize == 1) {
        for (auto& entry : m_srvPool) {
            if (entry.texPtr == tex && entry.subresource == subIdx) {
                outView.srvY = entry.srvY.Get();
                outView.srvUV = entry.srvUV.Get();
                outView.is10Bit = (td.Format == DXGI_FORMAT_P010);
                return true;
            }
        }

        if (m_srvPool.size() >= 6) {
            m_srvPool.erase(m_srvPool.begin());
        }

        SrvCacheEntry entry{};
        entry.texPtr = tex;
        entry.subresource = subIdx;

        bool p010 = (td.Format == DXGI_FORMAT_P010 || m_isP010);
        D3D11_SHADER_RESOURCE_VIEW_DESC yDesc{};
        yDesc.Format = p010 ? DXGI_FORMAT_R16_UNORM : DXGI_FORMAT_R8_UNORM;
        yDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        yDesc.Texture2D.MipLevels = 1;

        D3D11_SHADER_RESOURCE_VIEW_DESC uvDesc{};
        uvDesc.Format = p010 ? DXGI_FORMAT_R16G16_UNORM : DXGI_FORMAT_R8G8_UNORM;
        uvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
        uvDesc.Texture2D.MipLevels = 1;

        if (SUCCEEDED(m_device->CreateShaderResourceView(tex, &yDesc, &entry.srvY)) &&
            SUCCEEDED(m_device->CreateShaderResourceView(tex, &uvDesc, &entry.srvUV))) {
            outView.srvY = entry.srvY.Get();
            outView.srvUV = entry.srvUV.Get();
            outView.is10Bit = p010;
            m_srvPool.push_back(std::move(entry));
            return true;
        }
    }

    // Standard D3D11VA path: decoder pool textures are ArraySize > 1 and/or D3D11_BIND_DECODER-only.
    // Perform a zero-CPU-byte GPU-to-GPU CopySubresourceRegion into a single-slice BIND_SHADER_RESOURCE Texture2D!
    DXGI_FORMAT copyFmt = td.Format;
    if (copyFmt != DXGI_FORMAT_NV12 && copyFmt != DXGI_FORMAT_P010) {
        copyFmt = m_isP010 ? DXGI_FORMAT_P010 : DXGI_FORMAT_NV12;
    }
    if (!EnsureGpuCopyTextures(td.Width, td.Height, copyFmt)) {
        return false;
    }

    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
    m_device->GetImmediateContext(&ctx);
    if (!ctx) return false;

    ctx->CopySubresourceRegion(m_gpuCopyTex.Get(), 0, 0, 0, 0, tex, subIdx, nullptr);

    outView.srvY = m_gpuCopySrvY.Get();
    outView.srvUV = m_gpuCopySrvUV.Get();
    outView.is10Bit = (copyFmt == DXGI_FORMAT_P010);
    return (outView.srvY != nullptr && outView.srvUV != nullptr);
}

bool MFZeroCopyDecoder::EnsureCpuUploadTextures(uint32_t w, uint32_t h) {
    if (w == 0 || h == 0 || !m_device) return false;
    if (m_cpuTexW == w && m_cpuTexH == h) {
        if (m_isRGB32Fallback && m_cpuSrvRGBA) return true;
        if (!m_isRGB32Fallback && m_cpuSrvY && m_cpuSrvUV) return true;
    }

    m_cpuSrvY.Reset();
    m_cpuTexY.Reset();
    m_cpuSrvUV.Reset();
    m_cpuTexUV.Reset();
    m_cpuSrvRGBA.Reset();
    m_cpuTexRGBA.Reset();
    m_cpuTexW = w;
    m_cpuTexH = h;

    if (m_isRGB32Fallback) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = w;
        td.Height = h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_DYNAMIC;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        td.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(m_device->CreateTexture2D(&td, nullptr, &m_cpuTexRGBA))) return false;
        return SUCCEEDED(m_device->CreateShaderResourceView(m_cpuTexRGBA.Get(), nullptr, &m_cpuSrvRGBA));
    }

    D3D11_TEXTURE2D_DESC yDesc{};
    yDesc.Width = w;
    yDesc.Height = h;
    yDesc.MipLevels = 1;
    yDesc.ArraySize = 1;
    yDesc.Format = m_isP010 ? DXGI_FORMAT_R16_UNORM : DXGI_FORMAT_R8_UNORM;
    yDesc.SampleDesc.Count = 1;
    yDesc.Usage = D3D11_USAGE_DYNAMIC;
    yDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    yDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    if (FAILED(m_device->CreateTexture2D(&yDesc, nullptr, &m_cpuTexY))) return false;
    if (FAILED(m_device->CreateShaderResourceView(m_cpuTexY.Get(), nullptr, &m_cpuSrvY))) return false;

    D3D11_TEXTURE2D_DESC uvDesc = yDesc;
    uvDesc.Width = (std::max)(1u, w / 2);
    uvDesc.Height = (std::max)(1u, h / 2);
    uvDesc.Format = m_isP010 ? DXGI_FORMAT_R16G16_UNORM : DXGI_FORMAT_R8G8_UNORM;
    if (FAILED(m_device->CreateTexture2D(&uvDesc, nullptr, &m_cpuTexUV))) return false;
    return SUCCEEDED(m_device->CreateShaderResourceView(m_cpuTexUV.Get(), nullptr, &m_cpuSrvUV));
}

bool MFZeroCopyDecoder::UploadCpuBuffer(IMFMediaBuffer* buf, DecodedFrameView& outView) {
    if (!buf || !m_device || m_srcWidth == 0 || m_srcHeight == 0) return false;
    if (!EnsureCpuUploadTextures(m_srcWidth, m_srcHeight)) return false;

    BYTE* srcPtr = nullptr;
    LONG srcPitch = 0;
    DWORD curLen = 0;
    bool locked2D = false;

    Microsoft::WRL::ComPtr<IMF2DBuffer> buf2D;
    if (SUCCEEDED(buf->QueryInterface(IID_PPV_ARGS(&buf2D)))) {
        if (SUCCEEDED(buf2D->Lock2D(&srcPtr, &srcPitch))) {
            locked2D = true;
        }
    }
    if (!locked2D) {
        if (FAILED(buf->Lock(&srcPtr, nullptr, &curLen)) || !srcPtr) {
            return false;
        }
        if (m_isRGB32Fallback) srcPitch = static_cast<LONG>(m_srcWidth * 4);
        else if (m_isP010) srcPitch = static_cast<LONG>(m_srcWidth * 2);
        else srcPitch = static_cast<LONG>(m_srcWidth);
    }

    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
    m_device->GetImmediateContext(&ctx);

    bool ok = false;
    const ptrdiff_t signedPitch = static_cast<ptrdiff_t>(srcPitch);
    if (m_isRGB32Fallback) {
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(ctx->Map(m_cpuTexRGBA.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
            const uint32_t rowBytes = m_srcWidth * 4;
            for (uint32_t y = 0; y < m_srcHeight; ++y) {
                memcpy(static_cast<uint8_t*>(mapped.pData) + y * mapped.RowPitch,
                    srcPtr + static_cast<ptrdiff_t>(y) * signedPitch, rowBytes);
            }
            ctx->Unmap(m_cpuTexRGBA.Get(), 0);
            outView.srvRGBA = m_cpuSrvRGBA.Get();
            ok = (outView.srvRGBA != nullptr);
        }
    } else {
        const uint32_t bytesPerPx = m_isP010 ? 2u : 1u;
        const uint32_t yRowBytes = m_srcWidth * bytesPerPx;

        D3D11_MAPPED_SUBRESOURCE mapY{};
        if (SUCCEEDED(ctx->Map(m_cpuTexY.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapY))) {
            for (uint32_t y = 0; y < m_srcHeight; ++y) {
                memcpy(static_cast<uint8_t*>(mapY.pData) + y * mapY.RowPitch,
                    srcPtr + static_cast<ptrdiff_t>(y) * signedPitch, yRowBytes);
            }
            ctx->Unmap(m_cpuTexY.Get(), 0);
        }

        const uint8_t* uvBase = srcPtr + static_cast<ptrdiff_t>(m_srcHeight) * signedPitch;
        const uint32_t uvRows = (std::max)(1u, m_srcHeight / 2);
        const uint32_t uvRowBytes = ((std::max)(1u, m_srcWidth / 2)) * 2u * bytesPerPx;
        D3D11_MAPPED_SUBRESOURCE mapUV{};
        if (SUCCEEDED(ctx->Map(m_cpuTexUV.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapUV))) {
            for (uint32_t y = 0; y < uvRows; ++y) {
                memcpy(static_cast<uint8_t*>(mapUV.pData) + y * mapUV.RowPitch,
                    uvBase + static_cast<ptrdiff_t>(y) * signedPitch, uvRowBytes);
            }
            ctx->Unmap(m_cpuTexUV.Get(), 0);
        }

        outView.srvY = m_cpuSrvY.Get();
        outView.srvUV = m_cpuSrvUV.Get();
        ok = (outView.srvY != nullptr && outView.srvUV != nullptr);
    }

    if (locked2D && buf2D) buf2D->Unlock2D();
    else buf->Unlock();

    outView.width = m_srcWidth;
    outView.height = m_srcHeight;
    outView.isRGBA = m_isRGB32Fallback;
    outView.is10Bit = m_isP010;
    return ok;
}

bool MFZeroCopyDecoder::ReadNextVideoSample(DecodedFrameView& outView) {
    if (!m_reader) return false;

    Microsoft::WRL::ComPtr<IMFSample> sample;
    LONGLONG llPts = 0;
    bool rewound = false;

    for (int attempt = 0; attempt < 12; ++attempt) {
        DWORD streamIdx = 0;
        DWORD flags = 0;
        sample.Reset();

        HRESULT hr = m_reader->ReadSample(
            (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM,
            0, &streamIdx, &flags, &llPts, &sample);

        if (FAILED(hr)) return false;

        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            RefreshCurrentMediaType();
        }

        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            if (rewound) return false;
            rewound = true;
            if (m_loopMode == LoopMode::PingPong) {
                m_pingPongReverse = true;
                uint64_t effectiveEnd = (m_trimEndMs > m_trimStartMs) ? m_trimEndMs : m_durationMs;
                SeekMs(effectiveEnd > 33 ? effectiveEnd - 33 : m_trimStartMs);
            } else {
                SeekMs(m_trimStartMs);
            }
            continue;
        }

        if (sample) {
            break;
        }
    }

    if (!sample) return false;

    uint64_t ptsMs = (llPts >= 0) ? static_cast<uint64_t>(llPts / 10000LL) : m_currentPosMs;
    m_currentPosMs = ptsMs;
    m_nextSamplePtsMs = static_cast<double>(ptsMs);

    uint64_t effectiveEnd = (m_trimEndMs > m_trimStartMs) ? m_trimEndMs : m_durationMs;
    if (effectiveEnd > 0 && ptsMs >= effectiveEnd && !m_pingPongReverse) {
        if (m_loopMode == LoopMode::PingPong) {
            m_pingPongReverse = true;
        } else {
            SeekMs(m_trimStartMs);
        }
    }

    // Release previous sample before retaining current sample (keeps D3D11VA pool <= 2 surfaces)
    m_activeSample = sample;

    Microsoft::WRL::ComPtr<IMFMediaBuffer> buf;
    if (FAILED(sample->GetBufferByIndex(0, &buf))) return false;

    Microsoft::WRL::ComPtr<IMFDXGIBuffer> dxgiBuf;
    if (SUCCEEDED(buf.As(&dxgiBuf))) {
        Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
        UINT subIdx = 0;
        if (SUCCEEDED(dxgiBuf->GetResource(IID_PPV_ARGS(&tex))) &&
            SUCCEEDED(dxgiBuf->GetSubresourceIndex(&subIdx))) {
            outView.width = m_srcWidth;
            outView.height = m_srcHeight;
            outView.isRGBA = m_isRGB32Fallback;
            outView.is10Bit = m_isP010;
            outView.ptsMs = ptsMs;
            if (m_isRGB32Fallback) {
                D3D11_TEXTURE2D_DESC td{};
                tex->GetDesc(&td);
                if ((td.BindFlags & D3D11_BIND_SHADER_RESOURCE) != 0 && td.ArraySize == 1) {
                    if (!m_imageSrv || m_imageTex.Get() != tex.Get()) {
                        m_imageTex = tex;
                        m_imageSrv.Reset();
                        D3D11_SHADER_RESOURCE_VIEW_DESC sd{};
                        sd.Format = td.Format;
                        sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                        sd.Texture2D.MipLevels = 1;
                        m_device->CreateShaderResourceView(tex.Get(), &sd, &m_imageSrv);
                    }
                    outView.srvRGBA = m_imageSrv.Get();
                } else if (EnsureGpuCopyTextures(td.Width, td.Height, DXGI_FORMAT_B8G8R8A8_UNORM)) {
                    Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
                    m_device->GetImmediateContext(&ctx);
                    if (ctx) {
                        ctx->CopySubresourceRegion(m_gpuCopyTex.Get(), 0, 0, 0, 0, tex.Get(), subIdx, nullptr);
                        outView.srvRGBA = m_gpuCopySrvRGBA.Get();
                    }
                }
                if (outView.srvRGBA) {
                    m_cachedView = outView;
                    return true;
                }
                return false;
            }
            bool ok = GetOrCreateNV12SRVs(tex.Get(), subIdx, outView);
            if (ok) m_cachedView = outView;
            return ok;
        }
    }

    // Fallback when codec MFT yields a CPU buffer instead of IMFDXGIBuffer
    outView.ptsMs = ptsMs;
    if (UploadCpuBuffer(buf.Get(), outView)) {
        m_cachedView = outView;
        return true;
    }
    return false;
}

bool MFZeroCopyDecoder::Advance(double dtSec, float speed, DecodedFrameView& outView) {
    if (!m_isOpen) return false;

    if (m_isImage) {
        if (m_gifFrameCount > 1 && m_gifDecoder) {
            m_gifAccumSec += dtSec * speed;
            if (m_gifAccumSec >= m_gifFrameDelaySec) {
                m_gifAccumSec = 0.0;
                m_gifFrameIdx = (m_gifFrameIdx + 1) % m_gifFrameCount;

                Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
                Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
                Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
                if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
                    SUCCEEDED(m_gifDecoder->GetFrame(m_gifFrameIdx, &frame)) &&
                    SUCCEEDED(wic->CreateFormatConverter(&conv)) &&
                    SUCCEEDED(conv->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {

                    std::vector<uint8_t> pixels(static_cast<size_t>(m_srcWidth) * m_srcHeight * 4);
                    if (SUCCEEDED(conv->CopyPixels(nullptr, m_srcWidth * 4, static_cast<UINT>(pixels.size()), pixels.data()))) {
                        Microsoft::WRL::ComPtr<ID3D11DeviceContext> ctx;
                        m_device->GetImmediateContext(&ctx);
                        ctx->UpdateSubresource(m_imageTex.Get(), 0, nullptr, pixels.data(), m_srcWidth * 4, 0);
                    }
                }
            }
        }
        outView.srvRGBA = m_imageSrv.Get();
        outView.width = m_srcWidth;
        outView.height = m_srcHeight;
        outView.isRGBA = true;
        return outView.srvRGBA != nullptr;
    }

    if (m_pingPongReverse) {
        double stepMs = dtSec * 1000.0 * speed;
        m_reverseStepAccumMs += stepMs;
        double framePeriodMs = 1000.0 / (std::max)(m_srcFps, 15.0f);
        if (m_reverseStepAccumMs >= framePeriodMs) {
            m_reverseStepAccumMs -= framePeriodMs;
            if (m_currentPosMs <= m_trimStartMs + static_cast<uint64_t>(framePeriodMs)) {
                m_pingPongReverse = false;
                SeekMs(m_trimStartMs);
            } else {
                SeekMs(m_currentPosMs - static_cast<uint64_t>(framePeriodMs));
            }
            return ReadNextVideoSample(outView);
        }
        // Keep displaying active frame until next reverse step
        if (m_activeSample) {
            Microsoft::WRL::ComPtr<IMFMediaBuffer> buf;
            Microsoft::WRL::ComPtr<IMFDXGIBuffer> dxgiBuf;
            Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
            UINT subIdx = 0;
            if (SUCCEEDED(m_activeSample->GetBufferByIndex(0, &buf)) &&
                SUCCEEDED(buf.As(&dxgiBuf)) &&
                SUCCEEDED(dxgiBuf->GetResource(IID_PPV_ARGS(&tex))) &&
                SUCCEEDED(dxgiBuf->GetSubresourceIndex(&subIdx))) {
                outView.width = m_srcWidth;
                outView.height = m_srcHeight;
                outView.isRGBA = m_isRGB32Fallback;
                outView.is10Bit = m_isP010;
                if (!m_isRGB32Fallback) return GetOrCreateNV12SRVs(tex.Get(), subIdx, outView);
            }
        }
        return false;
    }

    m_playbackClockMs += dtSec * 1000.0 * speed;

    // Catch up / pace frames cleanly without unnecessary decoder spin
    if (m_nextSamplePtsMs < 0.0 || m_playbackClockMs >= m_nextSamplePtsMs) {
        if (ReadNextVideoSample(outView)) {
            if (m_nextSamplePtsMs > m_playbackClockMs + 250.0) {
                m_playbackClockMs = m_nextSamplePtsMs;
            }
            return true;
        }
    }

    if (m_cachedView.srvY || m_cachedView.srvRGBA) {
        outView = m_cachedView;
        outView.ptsMs = m_currentPosMs;
        return true;
    }
    return false;
}

} // namespace dsr

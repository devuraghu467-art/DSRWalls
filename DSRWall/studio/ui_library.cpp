#include "glass_theme.hpp"
#include <commdlg.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <shlwapi.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cwctype>
#include <filesystem>
#include <mutex>
#include <thread>
#include <unordered_map>

namespace fs = std::filesystem;

namespace dsr {

namespace {
struct ThumbEntry {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    bool requested = false;
    bool ready = false;
    bool failed = false;
};

std::mutex g_thumbMutex;
std::unordered_map<std::string, ThumbEntry> g_thumbs;

struct PendingThumbPixels {
    std::string id;
    uint32_t w = 0;
    uint32_t h = 0;
    std::vector<uint8_t> rgba;
};
std::vector<PendingThumbPixels> g_readyQueue;

bool ExtractImageThumb(const std::wstring& path, uint32_t& outW, uint32_t& outH, std::vector<uint8_t>& outRgba) {
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
    Microsoft::WRL::ComPtr<IWICBitmapDecoder> dec;
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    Microsoft::WRL::ComPtr<IWICBitmapScaler> scaler;
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;

    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return false;
    if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec))) return false;
    if (FAILED(dec->GetFrame(0, &frame))) return false;

    UINT w = 0, h = 0;
    frame->GetSize(&w, &h);
    if (w == 0 || h == 0) return false;

    UINT tw = 320, th = 180;
    if (FAILED(wic->CreateBitmapScaler(&scaler))) return false;
    if (FAILED(scaler->Initialize(frame.Get(), tw, th, WICBitmapInterpolationModeFant))) return false;
    if (FAILED(wic->CreateFormatConverter(&conv))) return false;
    if (FAILED(conv->Initialize(scaler.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return false;

    outW = tw;
    outH = th;
    outRgba.resize(tw * th * 4);
    return SUCCEEDED(conv->CopyPixels(nullptr, tw * 4, static_cast<UINT>(outRgba.size()), outRgba.data()));
}

bool ExtractVideoThumb(const std::wstring& path, uint32_t& outW, uint32_t& outH, std::vector<uint8_t>& outRgba,
                       uint32_t& metaW, uint32_t& metaH, uint32_t& metaFps, uint32_t& metaBr) {
    Microsoft::WRL::ComPtr<IMFAttributes> attrs;
    MFCreateAttributes(&attrs, 2);
    attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE);

    Microsoft::WRL::ComPtr<IMFSourceReader> reader;
    if (FAILED(MFCreateSourceReaderFromURL(path.c_str(), attrs.Get(), &reader))) return false;

    Microsoft::WRL::ComPtr<IMFMediaType> type;
    MFCreateMediaType(&type);
    type->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video);
    type->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
    if (FAILED(reader->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, nullptr, type.Get()))) return false;

    Microsoft::WRL::ComPtr<IMFMediaType> cur;
    if (SUCCEEDED(reader->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur))) {
        UINT32 num = 30, den = 1;
        MFGetAttributeSize(cur.Get(), MF_MT_FRAME_SIZE, &metaW, &metaH);
        MFGetAttributeRatio(cur.Get(), MF_MT_FRAME_RATE, &num, &den);
        cur->GetUINT32(MF_MT_AVG_BITRATE, &metaBr);
        metaFps = den > 0 ? num / den : 30;
        metaBr /= 1000;
    }

    PROPVARIANT seekPos;
    PropVariantInit(&seekPos);
    seekPos.vt = VT_I8;
    seekPos.hVal.QuadPart = 10000000LL; // 1s preview frame
    reader->SetCurrentPosition(GUID_NULL, seekPos);
    PropVariantClear(&seekPos);

    DWORD idx = 0, flags = 0;
    LONGLONG ts = 0;
    Microsoft::WRL::ComPtr<IMFSample> sample;
    for (int tries = 0; tries < 5; ++tries) {
        if (SUCCEEDED(reader->ReadSample((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, &idx, &flags, &ts, &sample)) && sample) {
            break;
        }
    }
    if (!sample) return false;

    Microsoft::WRL::ComPtr<IMFMediaBuffer> buf;
    if (FAILED(sample->GetBufferByIndex(0, &buf))) return false;

    BYTE* data = nullptr;
    DWORD curLen = 0;
    if (FAILED(buf->Lock(&data, nullptr, &curLen)) || !data || metaW == 0 || metaH == 0) return false;

    // Downsample to 320x180 RGBA on Studio worker thread (unloaded when Studio closes)
    outW = 320;
    outH = 180;
    outRgba.resize(outW * outH * 4);
    for (uint32_t y = 0; y < outH; ++y) {
        uint32_t sy = (y * metaH) / outH;
        for (uint32_t x = 0; x < outW; ++x) {
            uint32_t sx = (x * metaW) / outW;
            const uint8_t* src = data + (sy * metaW + sx) * 4;
            uint8_t* dst = outRgba.data() + (y * outW + x) * 4;
            dst[0] = src[2]; // R
            dst[1] = src[1]; // G
            dst[2] = src[0]; // B
            dst[3] = 255;
        }
    }
    buf->Unlock();
    return true;
}

void RequestThumbnailAsync(const WallpaperItem& item) {
    {
        std::lock_guard<std::mutex> lk(g_thumbMutex);
        auto& e = g_thumbs[item.id];
        if (e.requested) return;
        e.requested = true;
    }

    std::string id = item.id;
    std::wstring path = Utf8ToWide(item.path);
    std::thread([id, path]() {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        MFStartup(MF_VERSION, MFSTARTUP_NOSOCKET);

        PendingThumbPixels p;
        p.id = id;

        const wchar_t* ext = PathFindExtensionW(path.c_str());
        std::wstring extL = ext ? ext : L"";
        for (wchar_t& c : extL) c = static_cast<wchar_t>(std::towlower(c));

        bool ok = false;
        if (extL == L".png" || extL == L".jpg" || extL == L".jpeg" || extL == L".bmp" || extL == L".webp" || extL == L".gif") {
            ok = ExtractImageThumb(path, p.w, p.h, p.rgba);
        } else {
            uint32_t mw = 0, mh = 0, mfps = 0, mbr = 0;
            ok = ExtractVideoThumb(path, p.w, p.h, p.rgba, mw, mh, mfps, mbr);
        }

        if (ok) {
            std::lock_guard<std::mutex> lk(g_thumbMutex);
            g_readyQueue.push_back(std::move(p));
        } else {
            std::lock_guard<std::mutex> lk(g_thumbMutex);
            g_thumbs[id].failed = true;
        }

        MFShutdown();
        CoUninitialize();
    }).detach();
}

void UploadPendingThumbs(ID3D11Device* device) {
    if (!device) return;
    std::vector<PendingThumbPixels> local;
    {
        std::lock_guard<std::mutex> lk(g_thumbMutex);
        if (g_readyQueue.empty()) return;
        local.swap(g_readyQueue);
    }

    for (auto& p : local) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = p.w;
        td.Height = p.h;
        td.MipLevels = 1;
        td.ArraySize = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Usage = D3D11_USAGE_IMMUTABLE;
        td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        D3D11_SUBRESOURCE_DATA init{};
        init.pSysMem = p.rgba.data();
        init.SysMemPitch = p.w * 4;

        Microsoft::WRL::ComPtr<ID3D11Texture2D> tex;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
        if (SUCCEEDED(device->CreateTexture2D(&td, &init, &tex)) &&
            SUCCEEDED(device->CreateShaderResourceView(tex.Get(), nullptr, &srv))) {
            std::lock_guard<std::mutex> lk(g_thumbMutex);
            g_thumbs[p.id].srv = srv;
            g_thumbs[p.id].ready = true;
        }
    }
}
} // namespace

void FreeStudioThumbnails() {
    std::lock_guard<std::mutex> lk(g_thumbMutex);
    g_readyQueue.clear();
    g_thumbs.clear();
}

void AddMediaFilesToLibrary(StudioState& st, const std::vector<std::wstring>& files) {
    for (const auto& wf : files) {
        std::string utf8 = WideToUtf8(wf);
        std::string id = MakeWallpaperId(utf8);
        bool exists = false;
        for (const auto& w : st.config.library) {
            if (w.id == id) { exists = true; break; }
        }
        if (exists) continue;

        WallpaperItem item;
        item.id = id;
        item.path = utf8;
        item.title = WideToUtf8(fs::path(wf).stem().wstring());
        item.tags = { "4K" };
        st.config.library.push_back(item);
        if (st.config.activeWallpaperId.empty()) {
            st.config.activeWallpaperId = item.id;
        }
    }
    st.ApplyAndSync();
}

void RenderLibraryTab(StudioState& st) {
    UploadPendingThumbs(st.d3dDevice);

    if (theme::BeginGlassCard("##lib_toolbar", nullptr, ImVec2(0, 74))) {
        ImGui::SetNextItemWidth(280.0f);
        ImGui::InputTextWithHint("##search", "Search wallpapers, tags, codecs...", st.searchBuf, sizeof(st.searchBuf));
        ImGui::SameLine();

        const char* tags[] = { "All", "Favorites", "Nature", "Anime", "Samurai", "Aesthetic", "4K" };
        for (const char* t : tags) {
            bool active = (st.activeTagFilter == t);
            if (theme::GlassButton(t, ImVec2(0, 0), active)) {
                st.activeTagFilter = t;
            }
            ImGui::SameLine();
        }

        ImGui::SetCursorPosX(ImGui::GetWindowWidth() - 180.0f);
        if (theme::GlassButton("+ Add Media File", ImVec2(160, 0), true)) {
            wchar_t fileBuf[4096]{};
            OPENFILENAMEW ofn{};
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = st.hwnd;
            ofn.lpstrFilter = L"Wallpaper Media\0*.mp4;*.mkv;*.mov;*.webm;*.gif;*.webp;*.png;*.jpg;*.jpeg\0All Files\0*.*\0";
            ofn.lpstrFile = fileBuf;
            ofn.nMaxFile = ARRAYSIZE(fileBuf);
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_ALLOWMULTISELECT | OFN_EXPLORER;
            if (GetOpenFileNameW(&ofn)) {
                std::vector<std::wstring> picked;
                std::wstring dir = fileBuf;
                const wchar_t* p = fileBuf + dir.size() + 1;
                if (*p == 0) {
                    picked.push_back(dir);
                } else {
                    while (*p) {
                        picked.push_back((fs::path(dir) / p).wstring());
                        p += wcslen(p) + 1;
                    }
                }
                AddMediaFilesToLibrary(st, picked);
            }
        }
    }
    theme::EndGlassCard();

    ImGui::Spacing();

    if (st.config.library.empty()) {
        if (theme::BeginGlassCard("##empty_lib", "Your Liquid Glass Library is Empty", ImVec2(0, 240))) {
            ImGui::TextWrapped("Drag and drop any .mp4, .mkv, .mov, .webm, .gif, .webp, .png, or .jpg wallpaper anywhere onto this window, or click '+ Add Media File' above.");
            ImGui::Spacing();
            ImGui::TextColored(ImVec4(0.75f, 0.52f, 0.99f, 1.0f), "Tip: DSRWall decodes directly on GPU hardware (D3D11VA) keeping background RAM strictly under 20 MB.");
        }
        theme::EndGlassCard();
        return;
    }

    float availW = ImGui::GetContentRegionAvail().x;
    int cols = (std::max)(1, static_cast<int>(availW / 290.0f));
    float cardW = (availW - (cols - 1) * 14.0f) / static_cast<float>(cols);

    std::string searchLower = st.searchBuf;
    for (char& c : searchLower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    int visIdx = 0;
    for (size_t i = 0; i < st.config.library.size(); ++i) {
        auto& item = st.config.library[i];

        if (st.activeTagFilter == "Favorites" && !item.favorite) continue;
        if (st.activeTagFilter != "All" && st.activeTagFilter != "Favorites") {
            if (std::find(item.tags.begin(), item.tags.end(), st.activeTagFilter) == item.tags.end()) continue;
        }
        if (!searchLower.empty()) {
            std::string titleLow = item.title;
            for (char& c : titleLow) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (titleLow.find(searchLower) == std::string::npos) continue;
        }

        RequestThumbnailAsync(item);

        if (visIdx % cols != 0) ImGui::SameLine(0.0f, 14.0f);
        ++visIdx;

        bool isActive = (item.id == st.config.activeWallpaperId);
        std::string cardId = "##wp_card_" + item.id;
        if (theme::BeginGlassCard(cardId.c_str(), nullptr, ImVec2(cardW, 250.0f), true)) {
            ImVec2 thumbSize(cardW - 32.0f, (cardW - 32.0f) * 9.0f / 16.0f);
            ID3D11ShaderResourceView* srv = nullptr;
            {
                std::lock_guard<std::mutex> lk(g_thumbMutex);
                auto it = g_thumbs.find(item.id);
                if (it != g_thumbs.end() && it->second.ready) srv = it->second.srv.Get();
            }

            if (srv) {
                ImGui::Image(reinterpret_cast<ImTextureID>(static_cast<uintptr_t>(reinterpret_cast<uintptr_t>(srv))), thumbSize);
            } else {
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + thumbSize.x, p.y + thumbSize.y), IM_COL32(28, 18, 52, 220), 8.0f);
                ImGui::Dummy(thumbSize);
            }

            if (isActive) {
                ImVec2 minR = ImGui::GetItemRectMin();
                ImVec2 maxR = ImGui::GetItemRectMax();
                ImGui::GetWindowDrawList()->AddRect(minR, maxR, theme::kNeonOrchid, 6.0f, 0, 2.5f);
            }

            ImGui::Text("%s", item.title.c_str());
            std::string eff = ComputeEfficiencyRating(item.width ? item.width : 1920, item.height ? item.height : 1080, item.fps ? item.fps : 60, item.bitrateKbps, item.codec);
            ImU32 effCol = (eff == "Ultra-Light") ? theme::kEmerald : (eff == "Balanced" ? theme::kAmber : theme::kRose);
            theme::StatusPill(eff.c_str(), effCol);

            ImGui::SameLine();
            if (theme::GlassButton(isActive ? "Active" : "Apply", ImVec2(76, 28), !isActive)) {
                st.config.activeWallpaperId = item.id;
                st.ApplyAndSync();
            }
            ImGui::SameLine();
            if (theme::GlassButton(item.favorite ? "Fav *" : "Fav", ImVec2(58, 28), item.favorite)) {
                item.favorite = !item.favorite;
                SaveConfig(st.config);
            }
            ImGui::SameLine();
            if (theme::GlassButton("X", ImVec2(32, 28), false)) {
                st.config.library.erase(st.config.library.begin() + i);
                if (st.config.activeWallpaperId == item.id) {
                    st.config.activeWallpaperId = st.config.library.empty() ? "" : st.config.library[0].id;
                }
                st.ApplyAndSync();
                theme::EndGlassCard();
                break;
            }
        }
        theme::EndGlassCard();
    }
}

} // namespace dsr

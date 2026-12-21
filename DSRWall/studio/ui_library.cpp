#include "glass_theme.hpp"
#include "ipc_client.hpp"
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
#include <cstring>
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
    seekPos.hVal.QuadPart = 10000000LL;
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

    outW = 320;
    outH = 180;
    outRgba.resize(outW * outH * 4);
    for (uint32_t y = 0; y < outH; ++y) {
        uint32_t sy = (y * metaH) / outH;
        for (uint32_t x = 0; x < outW; ++x) {
            uint32_t sx = (x * metaW) / outW;
            const uint8_t* src = data + (sy * metaW + sx) * 4;
            uint8_t* dst = outRgba.data() + (y * outW + x) * 4;
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = 255;
        }
    }
    buf->Unlock();
    return true;
}

void RequestThumbnailAsync(const WallpaperItem& item) {
    if (item.builtinSceneIndex >= 0 || item.path.empty()) return;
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

std::string PrimaryCategory(const WallpaperItem& item) {
    for (const auto& t : item.tags) {
        if (t == "Base" || t == "Nature" || t == "Anime" || t == "Samurai" ||
            t == "Aesthetic" || t == "Cyberpunk" || t == "Cosmic" || t == "Custom") {
            return t;
        }
    }
    return item.builtinSceneIndex >= 0 ? "Live" : "Custom";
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
            if (w.id == id) {
                exists = true;
                st.config.activeWallpaperId = w.id;
                break;
            }
        }
        if (exists) continue;

        WallpaperItem item;
        item.id = id;
        item.path = utf8;
        item.title = WideToUtf8(fs::path(wf).stem().wstring());
        item.tags = { "Custom", "4K" };
        item.builtinSceneIndex = -1;
        st.config.library.insert(st.config.library.begin(), item);
        st.config.activeWallpaperId = item.id;
    }
    st.ApplyAndSync();
}

void OpenMediaFileDialog(StudioState& st) {
    wchar_t fileBuf[4096]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = st.hwnd;
    ofn.lpstrFilter = L"Wallpaper Media (*.mp4;*.mkv;*.mov;*.webm;*.gif;*.png;*.jpg)\0*.mp4;*.mkv;*.mov;*.webm;*.gif;*.webp;*.png;*.jpg;*.jpeg\0All Files\0*.*\0";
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

void RenderLibraryTab(StudioState& st) {
    UploadPendingThumbs(st.d3dDevice);

    WallpaperItem* active = st.GetActiveWallpaper();
    float availW = ImGui::GetContentRegionAvail().x;

    // 1. Hero Live Desktop Preview Stage (matching DesktopStage.tsx)
    if (theme::BeginGlassCard("##hero_stage", nullptr, ImVec2(0.0f, 344.0f))) {
        float stageW = (std::min)(545.0f, availW * 0.52f);
        float stageH = stageW * 9.0f / 16.0f;

        ID3D11ShaderResourceView* heroSrv = nullptr;
        if (active && active->builtinSceneIndex >= 0 && st.previewer) {
            float animT = st.telemetry.paused ? 4.2f : st.totalTimeSec;
            heroSrv = st.previewer->RenderHeroScene(active->builtinSceneIndex, animT, 16.0f / 9.0f);
        } else if (active) {
            RequestThumbnailAsync(*active);
            std::lock_guard<std::mutex> lk(g_thumbMutex);
            auto it = g_thumbs.find(active->id);
            if (it != g_thumbs.end() && it->second.ready) heroSrv = it->second.srv.Get();
        }

        ImVec2 stagePos = ImGui::GetCursorScreenPos();
        if (heroSrv) {
            ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(heroSrv)), ImVec2(stageW, stageH),
                ImVec2(0, 0), ImVec2(1, 1), ImVec4(1, 1, 1, 1), ImVec4(0.84f, 0.70f, 0.99f, 0.32f));
        } else {
            ImGui::GetWindowDrawList()->AddRectFilled(stagePos, ImVec2(stagePos.x + stageW, stagePos.y + stageH), IM_COL32(14, 10, 28, 240), 10.0f);
            ImGui::GetWindowDrawList()->AddRect(stagePos, ImVec2(stagePos.x + stageW, stagePos.y + stageH), theme::kSpecularBorder, 10.0f);
            ImGui::Dummy(ImVec2(stageW, stageH));
        }

        // Top-right badge over stage preview
        char stageBadge[64]{};
        if (st.telemetry.gamePaused) {
            snprintf(stageBadge, sizeof(stageBadge), "Stopped (Game Running)");
        } else if (st.telemetry.paused) {
            snprintf(stageBadge, sizeof(stageBadge), "Paused");
        } else {
            uint32_t fpsShow = active ? (active->display.targetFps == 0 ? 60u : active->display.targetFps) : 30u;
            if (st.config.power.performanceBoost) fpsShow = (std::min)(fpsShow, st.config.power.boostFpsCap);
            snprintf(stageBadge, sizeof(stageBadge), "%u FPS  |  Live Desktop", fpsShow);
        }
        ImVec2 badgeSz = ImGui::CalcTextSize(stageBadge);
        ImVec2 bMin(stagePos.x + stageW - badgeSz.x - 24.0f, stagePos.y + 10.0f);
        ImVec2 bMax(stagePos.x + stageW - 10.0f, stagePos.y + 32.0f);
        ImGui::GetWindowDrawList()->AddRectFilled(bMin, bMax, IM_COL32(9, 6, 18, 200), 8.0f);
        ImGui::GetWindowDrawList()->AddRect(bMin, bMax, IM_COL32(192, 132, 252, 95), 8.0f);
        ImGui::GetWindowDrawList()->AddText(ImVec2(bMin.x + 7.0f, bMin.y + 4.0f), theme::kTextPrimary, stageBadge);

        // Right-side summary & playback actions
        ImGui::SameLine(0.0f, 22.0f);
        ImGui::BeginGroup();
        ImGui::TextColored(ImVec4(0.75f, 0.56f, 0.99f, 1.0f), "ACTIVE DESKTOP WALLPAPER");
        ImGui::SetWindowFontScale(1.32f);
        ImGui::Text("%s", active ? active->title.c_str() : "No Wallpaper Selected");
        ImGui::SetWindowFontScale(1.0f);
        if (active) {
            std::string cat = PrimaryCategory(*active);
            ImGui::TextColored(ImVec4(0.72f, 0.67f, 0.86f, 0.88f), "%s  |  %s  |  Always-On Seamless",
                cat.c_str(), active->builtinSceneIndex >= 0 ? "4K Live Shader" : "Local MP4 / D3D11VA");
        }
        ImGui::Spacing();

        float infoW = (std::max)(260.0f, ImGui::GetContentRegionAvail().x);
        if (theme::BeginGlassCard("##hero_meta_1", nullptr, ImVec2(infoW, 88.0f))) {
            ImGui::TextColored(ImVec4(0.72f, 0.67f, 0.86f, 0.85f), "Playback Engine:");
            ImGui::SameLine(155.0f);
            ImGui::Text("%s", st.telemetry.codecName);

            ImGui::TextColored(ImVec4(0.72f, 0.67f, 0.86f, 0.85f), "Desktop Host:");
            ImGui::SameLine(155.0f);
            ImGui::Text("%s", st.telemetry.winHostMode);

            ImGui::TextColored(ImVec4(0.72f, 0.67f, 0.86f, 0.85f), "Tray Private RAM:");
            ImGui::SameLine(155.0f);
            ImGui::TextColored(st.telemetry.daemonPrivateRamMB < 20.0
                ? ImVec4(0.20f, 0.86f, 0.60f, 1.0f)
                : ImVec4(0.96f, 0.72f, 0.25f, 1.0f),
                "%.1f MB  (SSD Writes: 0/min)", st.telemetry.daemonPrivateRamMB);
        }
        theme::EndGlassCard();

        ImGui::Spacing();
        bool isPaused = (st.telemetry.paused != 0);
        if (theme::GlassButton(isPaused ? "Resume" : "Pause", ImVec2(96.0f, 34.0f), !isPaused)) {
            TelemetrySnapshot snap{};
            IpcClient::SendCommand(IpcCommand::SetPause, &snap, isPaused ? 0u : 1u);
            st.telemetry = snap;
        }
        ImGui::SameLine();
        bool isMuted = st.config.audio.mutedByDefault;
        if (theme::GlassButton(isMuted ? "Muted" : "Audio On", ImVec2(96.0f, 34.0f), false)) {
            st.config.audio.mutedByDefault = !isMuted;
            st.ApplyAndSync();
        }
        ImGui::SameLine();
        if (theme::GlassButton("Next Wallpaper", ImVec2(130.0f, 34.0f), false)) {
            if (st.onNextWallpaper) st.onNextWallpaper();
        }
        ImGui::EndGroup();
    }
    theme::EndGlassCard();

    ImGui::Spacing();

    // 2. Search + Status Telemetry + Quick Toggle Buttons (Stop on Game & Eco Cool)
    ImGui::SetNextItemWidth(300.0f);
    ImGui::InputTextWithHint("##search", "Filter 36 wallpapers or themes...", st.searchBuf, sizeof(st.searchBuf));

    ImGui::SameLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImVec4(0.75f, 0.69f, 0.88f, 0.88f),
        "%zu Wallpapers  |  Engine: %.1f MB  |  %s",
        st.config.library.size(),
        st.telemetry.daemonPrivateRamMB,
        st.config.power.performanceBoost ? "Eco Cool 30 FPS" : "Low-Power");

    float rightBtnsX = ImGui::GetWindowWidth() - 320.0f;
    if (rightBtnsX > ImGui::GetCursorPosX() + 12.0f) {
        ImGui::SameLine(rightBtnsX);
    } else {
        ImGui::SameLine();
    }

    bool stopOnGame = st.config.power.pauseWhenGameRunning;
    if (theme::GlassButton(stopOnGame ? "Stop on Game: On" : "Stop on Game: Off", ImVec2(160.0f, 32.0f), stopOnGame)) {
        st.config.power.pauseWhenGameRunning = !stopOnGame;
        st.ApplyAndSync();
    }
    ImGui::SameLine();
    bool ecoCool = st.config.power.performanceBoost;
    if (theme::GlassButton(ecoCool ? "Eco Cool: On" : "Eco Cool: Off", ImVec2(134.0f, 32.0f), ecoCool)) {
        st.config.power.performanceBoost = !ecoCool;
        st.ApplyAndSync();
    }

    ImGui::Spacing();

    // 3. Clean Category Filter Pills
    const char* categories[] = { "All", "Base", "Nature", "Anime", "Samurai", "Aesthetic", "Cyberpunk", "Cosmic", "Favorites", "Custom" };
    bool hasCustom = false;
    for (const auto& w : st.config.library) {
        if (w.builtinSceneIndex < 0) { hasCustom = true; break; }
    }
    for (int ci = 0; ci < IM_ARRAYSIZE(categories); ++ci) {
        const char* cat = categories[ci];
        if (strcmp(cat, "Custom") == 0 && !hasCustom) continue;
        if (ci > 0) ImGui::SameLine(0.0f, 8.0f);
        bool selected = (st.activeTagFilter == cat);
        if (theme::GlassButton(cat, ImVec2(0.0f, 28.0f), selected)) {
            st.activeTagFilter = cat;
        }
    }

    ImGui::Spacing();
    ImGui::Spacing();

    // 4. Wallpaper Grid (3 columns)
    int cols = (std::max)(1, static_cast<int>((availW + 16.0f) / 360.0f));
    float cardW = (availW - (cols - 1) * 16.0f) / static_cast<float>(cols);
    float thumbH = (cardW - 28.0f) * 9.0f / 16.0f;
    float cardH = thumbH + 74.0f;

    std::string searchLower = st.searchBuf;
    for (char& c : searchLower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));

    int visIdx = 0;
    for (size_t i = 0; i < st.config.library.size(); ++i) {
        auto& item = st.config.library[i];

        if (st.activeTagFilter == "Favorites" && !item.favorite) continue;
        if (st.activeTagFilter == "Custom" && item.builtinSceneIndex >= 0) continue;
        if (st.activeTagFilter != "All" && st.activeTagFilter != "Favorites" && st.activeTagFilter != "Custom") {
            if (std::find(item.tags.begin(), item.tags.end(), st.activeTagFilter) == item.tags.end()) continue;
        }
        if (!searchLower.empty()) {
            std::string hay = item.title + " " + PrimaryCategory(item);
            for (char& c : hay) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (hay.find(searchLower) == std::string::npos) continue;
        }

        if (visIdx % cols != 0) ImGui::SameLine(0.0f, 16.0f);
        ++visIdx;

        bool isActive = (active && item.id == active->id);
        std::string cardId = "##wp_card_" + item.id;

        if (isActive) {
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.753f, 0.518f, 0.988f, 0.72f));
        }
        if (theme::BeginGlassCard(cardId.c_str(), nullptr, ImVec2(cardW, cardH), true)) {
            ImVec2 thumbSize(cardW - 28.0f, thumbH);
            ID3D11ShaderResourceView* srv = nullptr;
            if (item.builtinSceneIndex >= 0 && st.previewer) {
                bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
                srv = st.previewer->GetOrRenderThumbnail(item.builtinSceneIndex, st.totalTimeSec, hovered);
            } else {
                RequestThumbnailAsync(item);
                std::lock_guard<std::mutex> lk(g_thumbMutex);
                auto it = g_thumbs.find(item.id);
                if (it != g_thumbs.end() && it->second.ready) srv = it->second.srv.Get();
            }

            if (srv) {
                ImGui::Image(static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(srv)), thumbSize);
            } else {
                ImVec2 p = ImGui::GetCursorScreenPos();
                ImGui::GetWindowDrawList()->AddRectFilled(p, ImVec2(p.x + thumbSize.x, p.y + thumbSize.y), IM_COL32(20, 14, 38, 235), 8.0f);
                ImGui::Dummy(thumbSize);
            }

            ImGui::Spacing();
            ImGui::BeginGroup();
            ImGui::Text("%s", item.title.c_str());
            std::string cat = PrimaryCategory(item);
            ImGui::TextColored(ImVec4(0.72f, 0.67f, 0.86f, 0.78f), "%s  |  %s",
                cat.c_str(), item.builtinSceneIndex >= 0 ? "4K Live" : "Local MP4");
            ImGui::EndGroup();

            float btnRowX = cardW - (item.builtinSceneIndex < 0 ? 124.0f : 88.0f);
            ImGui::SameLine(btnRowX);
            if (theme::GlassButton(isActive ? "Active" : "Apply", ImVec2(72.0f, 30.0f), isActive)) {
                st.config.activeWallpaperId = item.id;
                st.ApplyAndSync();
            }
            if (item.builtinSceneIndex < 0) {
                ImGui::SameLine(0.0f, 6.0f);
                if (theme::GlassButton("X", ImVec2(30.0f, 30.0f), false)) {
                    st.config.library.erase(st.config.library.begin() + i);
                    if (st.config.activeWallpaperId == item.id && !st.config.library.empty()) {
                        st.config.activeWallpaperId = st.config.library[0].id;
                    }
                    st.ApplyAndSync();
                    theme::EndGlassCard();
                    if (isActive) ImGui::PopStyleColor();
                    break;
                }
            }
        }
        theme::EndGlassCard();
        if (isActive) ImGui::PopStyleColor();
    }

    // 5. Dropzone Card at end of Grid for Any Local .MP4
    if (visIdx % cols != 0) ImGui::SameLine(0.0f, 16.0f);
    if (theme::BeginGlassCard("##dropzone_card", nullptr, ImVec2(cardW, cardH), true)) {
        ImGui::SetCursorPosY(cardH * 0.34f);
        float textW = ImGui::CalcTextSize("Load Any .MP4 Wallpaper").x;
        ImGui::SetCursorPosX((cardW - textW) * 0.5f);
        ImGui::TextColored(ImVec4(0.95f, 0.92f, 1.0f, 1.0f), "Load Any .MP4 Wallpaper");

        float subW = ImGui::CalcTextSize("Click to browse or drop file here").x;
        ImGui::SetCursorPosX((cardW - subW) * 0.5f);
        ImGui::TextColored(ImVec4(0.74f, 0.68f, 0.88f, 0.80f), "Click to browse or drop file here");

        ImGui::Spacing();
        ImGui::SetCursorPosX((cardW - 140.0f) * 0.5f);
        if (theme::GlassButton("+ Browse .MP4", ImVec2(140.0f, 32.0f), true)) {
            OpenMediaFileDialog(st);
        }
    }
    theme::EndGlassCard();
}

} // namespace dsr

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
#include <cmath>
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

    UINT tw = 480, th = 270;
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

    outW = 480;
    outH = 270;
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
    const float uiScale = (std::max)(1.0f, ImGui::GetFontSize() / 16.5f);
    const float availW = ImGui::GetContentRegionAvail().x;
    const float lineH = ImGui::GetTextLineHeight();
    const float frameH = ImGui::GetFrameHeight();

    // 1. Hero Live Desktop Preview Stage (matching DesktopStage.tsx)
    const float cardPad = 18.0f * uiScale;
    const float stageW = std::floor((std::min)(540.0f * uiScale, (availW - cardPad * 2.0f) * 0.50f));
    const float stageH = std::floor(stageW * 9.0f / 16.0f);
    const float minRightH = lineH * 9.5f + frameH + 64.0f * uiScale;
    const float innerHeroH = (std::max)(stageH, minRightH);
    const float heroCardH = innerHeroH + cardPad * 2.0f;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.082f, 0.055f, 0.157f, 0.66f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 16.0f * uiScale);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(cardPad, cardPad));
    if (ImGui::BeginChild("##hero_stage", ImVec2(0.0f, heroCardH), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 hPos = ImGui::GetWindowPos();
        ImVec2 hSize = ImGui::GetWindowSize();
        dl->AddLine(
            ImVec2(hPos.x + 16.0f * uiScale, hPos.y + 1.0f),
            ImVec2(hPos.x + hSize.x - 16.0f * uiScale, hPos.y + 1.0f),
            IM_COL32(233, 213, 255, 68), 1.0f);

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
        stagePos.y += (innerHeroH - stageH) * 0.5f;
        ImVec2 stageMax(stagePos.x + stageW, stagePos.y + stageH);
        const float stageRound = 12.0f * uiScale;

        if (heroSrv) {
            dl->AddImageRounded(
                static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(heroSrv)),
                stagePos, stageMax, ImVec2(0, 0), ImVec2(1, 1),
                IM_COL32_WHITE, stageRound);
        } else {
            dl->AddRectFilled(stagePos, stageMax, IM_COL32(14, 10, 28, 240), stageRound);
        }

        // Top-right translucent status badge inside 16:9 stage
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
        float bPadX = 9.0f * uiScale, bPadY = 4.0f * uiScale;
        ImVec2 bMin(stageMax.x - badgeSz.x - bPadX * 2.0f - 10.0f * uiScale, stagePos.y + 10.0f * uiScale);
        ImVec2 bMax(stageMax.x - 10.0f * uiScale, bMin.y + badgeSz.y + bPadY * 2.0f);
        dl->AddRectFilled(bMin, bMax, IM_COL32(9, 6, 18, 205), 8.0f * uiScale);
        dl->AddRect(bMin, bMax, IM_COL32(216, 180, 254, 70), 8.0f * uiScale);
        dl->AddText(ImVec2(bMin.x + bPadX, bMin.y + bPadY), theme::kTextPrimary, stageBadge);

        // Simulated Windows Desktop taskbar strip along bottom of 16:9 stage (matching DesktopStage.tsx)
        float taskH = 26.0f * uiScale;
        ImVec2 taskMin(stagePos.x, stageMax.y - taskH);
        dl->AddRectFilled(taskMin, stageMax, IM_COL32(9, 6, 18, 198), stageRound, ImDrawFlags_RoundCornersBottom);
        dl->AddLine(taskMin, ImVec2(stageMax.x, taskMin.y), IM_COL32(216, 180, 254, 42), 1.0f);
        theme::DrawVectorIcon(dl, 2, ImVec2(taskMin.x + 16.0f * uiScale, taskMin.y + taskH * 0.5f), 6.0f * uiScale, IM_COL32(192, 132, 252, 230));
        const char* taskLabel = st.telemetry.gamePaused ? "Desktop Guarded" : "Windows Desktop";
        dl->AddText(ImVec2(taskMin.x + 28.0f * uiScale, taskMin.y + (taskH - lineH) * 0.5f), IM_COL32(233, 224, 255, 220), taskLabel);
        dl->AddRectFilled(
            ImVec2(stagePos.x + stageW * 0.5f - 20.0f * uiScale, taskMin.y + taskH * 0.5f - 2.0f),
            ImVec2(stagePos.x + stageW * 0.5f + 20.0f * uiScale, taskMin.y + taskH * 0.5f + 2.0f),
            IM_COL32(216, 180, 254, 72), 2.0f);
        const char* rightTask = "Native  |  <20 MB";
        ImVec2 rtSz = ImGui::CalcTextSize(rightTask);
        dl->AddText(ImVec2(stageMax.x - rtSz.x - 10.0f * uiScale, taskMin.y + (taskH - lineH) * 0.5f), IM_COL32(186, 174, 218, 200), rightTask);

        // Crisp rounded border around entire 16:9 stage preview
        dl->AddRect(stagePos, stageMax, IM_COL32(216, 180, 254, 58), stageRound, 0, 1.0f);

        // Reserve left stage space cleanly and jump to right inspector column
        ImGui::SetCursorScreenPos(stagePos);
        ImGui::Dummy(ImVec2(stageW, innerHeroH));
        ImGui::SameLine(0.0f, 22.0f * uiScale);

        float rightColX = ImGui::GetCursorScreenPos().x;
        float rightColY = hPos.y + cardPad;
        float rightColW = (std::max)(240.0f, (hPos.x + hSize.x - cardPad) - rightColX);

        ImGui::SetCursorScreenPos(ImVec2(rightColX, rightColY));
        ImGui::BeginGroup();

        std::string catUpper = active ? PrimaryCategory(*active) : "LIVE";
        for (char& c : catUpper) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        ImGui::TextColored(ImVec4(0.75f, 0.56f, 0.99f, 1.0f), "ACTIVE WALLPAPER   |   %s", catUpper.c_str());

        ImGui::SetWindowFontScale(1.36f);
        ImGui::PushClipRect(ImVec2(rightColX, rightColY), ImVec2(rightColX + rightColW, rightColY + lineH * 2.5f), true);
        ImGui::Text("%s", active ? active->title.c_str() : "No Wallpaper Selected");
        ImGui::PopClipRect();
        ImGui::SetWindowFontScale(1.0f);

        if (active) {
            ImGui::TextColored(ImVec4(0.73f, 0.68f, 0.87f, 0.86f), "%s   |   Always-On Seamless",
                active->builtinSceneIndex >= 0 ? "4K Live GPU Shader" : "Local MP4 / D3D11VA Zero-Copy");
        }

        // Open key-value hairline divider rows (zero cramped inner box clipping!)
        float rowY = ImGui::GetCursorScreenPos().y + 10.0f * uiScale;
        dl->AddLine(ImVec2(rightColX, rowY), ImVec2(rightColX + rightColW, rowY), IM_COL32(216, 180, 254, 34), 1.0f);
        rowY += 10.0f * uiScale;

        auto drawKvRow = [&](const char* k, const char* v, ImVec4 vCol) {
            dl->AddText(ImVec2(rightColX, rowY), IM_COL32(186, 174, 218, 210), k);
            ImVec2 vSz = ImGui::CalcTextSize(v);
            dl->AddText(ImVec2(rightColX + rightColW - vSz.x, rowY), ImGui::ColorConvertFloat4ToU32(vCol), v);
            rowY += lineH + 8.0f * uiScale;
        };

        drawKvRow("Playback Engine", st.telemetry.codecName[0] ? st.telemetry.codecName : "HLSL Live GPU", ImVec4(0.95f, 0.93f, 1.0f, 1.0f));
        drawKvRow("Desktop Host", st.telemetry.winHostMode[0] ? st.telemetry.winHostMode : "Win11 24H2+ Layered", ImVec4(0.95f, 0.93f, 1.0f, 1.0f));

        char ramStr[64]{};
        snprintf(ramStr, sizeof(ramStr), "%.1f MB  (< 20 MB Target)", st.telemetry.daemonPrivateRamMB);
        ImVec4 ramCol = st.telemetry.daemonPrivateRamMB < 20.0
            ? ImVec4(0.20f, 0.88f, 0.62f, 1.0f)
            : ImVec4(0.96f, 0.72f, 0.25f, 1.0f);
        drawKvRow("Background Engine RAM", ramStr, ramCol);
        drawKvRow("Background SSD Writes", "0 / min  (Zero Disk Cache)", ImVec4(0.20f, 0.88f, 0.62f, 1.0f));

        dl->AddLine(ImVec2(rightColX, rowY), ImVec2(rightColX + rightColW, rowY), IM_COL32(216, 180, 254, 34), 1.0f);

        // Pin bottom action row cleanly inside hero card
        float btnH = frameH + 2.0f * uiScale;
        float btnY = (std::max)(rowY + 12.0f * uiScale, hPos.y + heroCardH - cardPad - btnH);
        ImGui::SetCursorScreenPos(ImVec2(rightColX, btnY));

        bool isPaused = (st.telemetry.paused != 0);
        float b1W = 96.0f * uiScale, b2W = 96.0f * uiScale, b3W = (std::max)(128.0f * uiScale, rightColW - b1W - b2W - 16.0f * uiScale);
        if (theme::GlassButton(isPaused ? "Resume" : "Pause", ImVec2(b1W, btnH), !isPaused)) {
            TelemetrySnapshot snap{};
            IpcClient::SendCommand(IpcCommand::SetPause, &snap, isPaused ? 0u : 1u);
            st.telemetry = snap;
        }
        ImGui::SameLine(0.0f, 8.0f * uiScale);
        bool isMuted = st.config.audio.mutedByDefault;
        if (theme::GlassButton(isMuted ? "Muted" : "Audio On", ImVec2(b2W, btnH), false)) {
            st.config.audio.mutedByDefault = !isMuted;
            st.ApplyAndSync();
        }
        ImGui::SameLine(0.0f, 8.0f * uiScale);
        if (theme::GlassButton("Next Wallpaper", ImVec2(b3W, btnH), false)) {
            if (st.onNextWallpaper) st.onNextWallpaper();
        }

        ImGui::EndGroup();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    ImGui::Spacing();

    // 2. Search + Status Telemetry + Quick Toggle Buttons (Stop on Game & Eco Cool)
    ImGui::SetNextItemWidth((std::min)(295.0f * uiScale, availW * 0.30f));
    ImGui::InputTextWithHint("##search", "Filter 36 wallpapers or themes...", st.searchBuf, sizeof(st.searchBuf));

    ImGui::SameLine(0.0f, 12.0f * uiScale);
    ImGui::AlignTextToFramePadding();
    ImGui::TextColored(ImVec4(0.75f, 0.69f, 0.88f, 0.88f),
        "%zu Wallpapers  |  Engine: %.1f MB  |  %s",
        st.config.library.size(),
        st.telemetry.daemonPrivateRamMB,
        st.config.power.performanceBoost ? "Eco Cool 30 FPS" : "Low-Power");

    float gBtnW = 158.0f * uiScale;
    float eBtnW = 132.0f * uiScale;
    float toggleGroupW = gBtnW + eBtnW + 10.0f * uiScale;
    float rightStart = availW - toggleGroupW;
    if (rightStart > ImGui::GetCursorPosX() + 12.0f * uiScale) {
        ImGui::SameLine(rightStart);
    } else {
        ImGui::Spacing();
    }

    bool stopOnGame = st.config.power.pauseWhenGameRunning;
    if (theme::GlassButton(stopOnGame ? "Stop on Game: On" : "Stop on Game: Off", ImVec2(gBtnW, frameH), stopOnGame)) {
        st.config.power.pauseWhenGameRunning = !stopOnGame;
        st.ApplyAndSync();
    }
    ImGui::SameLine(0.0f, 10.0f * uiScale);
    bool ecoCool = st.config.power.performanceBoost;
    if (theme::GlassButton(ecoCool ? "Eco Cool: On" : "Eco Cool: Off", ImVec2(eBtnW, frameH), ecoCool)) {
        st.config.power.performanceBoost = !ecoCool;
        st.ApplyAndSync();
    }

    ImGui::Spacing();

    // 3. Clean Category Filter Pills (with responsive wrap)
    const char* categories[] = { "All", "Base", "Nature", "Anime", "Samurai", "Aesthetic", "Cyberpunk", "Cosmic", "Favorites", "Custom" };
    bool hasCustom = false;
    for (const auto& w : st.config.library) {
        if (w.builtinSceneIndex < 0) { hasCustom = true; break; }
    }
    float rowCursorX = 0.0f;
    for (int ci = 0; ci < IM_ARRAYSIZE(categories); ++ci) {
        const char* cat = categories[ci];
        if (strcmp(cat, "Custom") == 0 && !hasCustom) continue;
        float pillW = ImGui::CalcTextSize(cat).x + 24.0f * uiScale;
        if (rowCursorX > 0.0f && rowCursorX + pillW <= availW) {
            ImGui::SameLine(0.0f, 8.0f * uiScale);
            rowCursorX += pillW + 8.0f * uiScale;
        } else {
            rowCursorX = pillW + 8.0f * uiScale;
        }
        bool selected = (st.activeTagFilter == cat);
        if (theme::GlassButton(cat, ImVec2(pillW, 29.0f * uiScale), selected)) {
            st.activeTagFilter = cat;
        }
    }

    ImGui::Spacing();
    ImGui::Spacing();

    // 4. Full-Bleed Wallpaper Grid (matching src/App.tsx rounded-2xl cards)
    float gap = 16.0f * uiScale;
    int cols = (std::max)(1, static_cast<int>((availW + gap) / (340.0f * uiScale)));
    float cardW = std::floor((availW - (cols - 1) * gap) / static_cast<float>(cols));
    float thumbH = std::floor(cardW * 9.0f / 16.0f);
    float footerH = std::floor(lineH * 2.0f + 34.0f * uiScale);
    float cardH = thumbH + footerH;
    float cardRound = 15.0f * uiScale;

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

        if (visIdx % cols != 0) ImGui::SameLine(0.0f, gap);
        ++visIdx;

        bool isActive = (active && item.id == active->id);
        std::string cardId = "##wp_card_" + item.id;

        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.082f, 0.059f, 0.161f, 0.68f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, cardRound);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        if (ImGui::BeginChild(cardId.c_str(), ImVec2(cardW, cardH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 cPos = ImGui::GetWindowPos();
            ImVec2 cMax(cPos.x + cardW, cPos.y + cardH);
            ImVec2 thumbMax(cPos.x + cardW, cPos.y + thumbH);
            bool hovered = ImGui::IsWindowHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

            // Full-bleed edge-to-edge 16:9 top thumbnail
            ID3D11ShaderResourceView* srv = nullptr;
            if (item.builtinSceneIndex >= 0 && st.previewer) {
                srv = st.previewer->GetOrRenderThumbnail(item.builtinSceneIndex, st.totalTimeSec, hovered);
            } else {
                RequestThumbnailAsync(item);
                std::lock_guard<std::mutex> lk(g_thumbMutex);
                auto it = g_thumbs.find(item.id);
                if (it != g_thumbs.end() && it->second.ready) srv = it->second.srv.Get();
            }

            if (srv) {
                dl->AddImageRounded(
                    static_cast<ImTextureID>(reinterpret_cast<uintptr_t>(srv)),
                    cPos, thumbMax, ImVec2(0, 0), ImVec2(1, 1),
                    IM_COL32_WHITE, cardRound, ImDrawFlags_RoundCornersTop);
            } else {
                dl->AddRectFilled(cPos, thumbMax, IM_COL32(20, 14, 38, 240), cardRound, ImDrawFlags_RoundCornersTop);
            }

            // Clicking thumbnail applies wallpaper immediately
            ImGui::SetCursorScreenPos(cPos);
            if (ImGui::InvisibleButton("##thumb_click", ImVec2(cardW, thumbH))) {
                st.config.activeWallpaperId = item.id;
                st.ApplyAndSync();
            }

            // Padded clean footer
            float padX = 14.0f * uiScale;
            float applyW = 74.0f * uiScale;
            float delW = (item.builtinSceneIndex < 0) ? 30.0f * uiScale : 0.0f;
            float btnGap = (item.builtinSceneIndex < 0) ? 6.0f * uiScale : 0.0f;
            float btnAreaW = applyW + delW + btnGap;
            float footerBtnH = 30.0f * uiScale;

            float textMaxX = cPos.x + cardW - padX - btnAreaW - 8.0f * uiScale;
            float textY = cPos.y + thumbH + (footerH - (lineH * 2.0f + 4.0f * uiScale)) * 0.5f;

            ImGui::PushClipRect(ImVec2(cPos.x + padX, cPos.y + thumbH), ImVec2(textMaxX, cMax.y), true);
            dl->AddText(ImVec2(cPos.x + padX, textY), theme::kTextPrimary, item.title.c_str());
            std::string cat = PrimaryCategory(item);
            std::string subLine = cat + "  |  " + (item.builtinSceneIndex >= 0 ? "4K Live  |  Continuous" : "Local MP4  |  D3D11VA");
            dl->AddText(ImVec2(cPos.x + padX, textY + lineH + 4.0f * uiScale), IM_COL32(186, 174, 218, 185), subLine.c_str());
            ImGui::PopClipRect();

            float btnStartX = cPos.x + cardW - padX - btnAreaW;
            float btnPosY = cPos.y + thumbH + (footerH - footerBtnH) * 0.5f;
            ImGui::SetCursorScreenPos(ImVec2(btnStartX, btnPosY));
            if (theme::GlassButton(isActive ? "Active" : "Apply", ImVec2(applyW, footerBtnH), isActive)) {
                st.config.activeWallpaperId = item.id;
                st.ApplyAndSync();
            }

            bool erasedItem = false;
            if (item.builtinSceneIndex < 0) {
                ImGui::SameLine(0.0f, btnGap);
                if (theme::GlassButton("X", ImVec2(delW, footerBtnH), false)) {
                    st.config.library.erase(st.config.library.begin() + i);
                    if (st.config.activeWallpaperId == item.id && !st.config.library.empty()) {
                        st.config.activeWallpaperId = st.config.library[0].id;
                    }
                    st.ApplyAndSync();
                    erasedItem = true;
                }
            }

            // Draw crisp rounded liquid glass border OVER thumbnail & footer corners
            ImU32 borderCol = isActive
                ? IM_COL32(192, 132, 252, 185)
                : (hovered ? IM_COL32(192, 132, 252, 115) : IM_COL32(216, 180, 254, 42));
            dl->AddRect(cPos, cMax, borderCol, cardRound, 0, isActive ? 1.6f : 1.0f);

            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor();
            if (erasedItem) break;
        } else {
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor();
        }
    }

    // 5. Dropzone Card at end of Grid for Any Local .MP4
    if (visIdx % cols != 0) ImGui::SameLine(0.0f, gap);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.062f, 0.043f, 0.125f, 0.56f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, cardRound);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f * uiScale, 14.0f * uiScale));
    if (ImGui::BeginChild("##dropzone_card", ImVec2(cardW, cardH), ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar)) {
        ImGui::SetCursorPosY(cardH * 0.32f);
        const char* dzTitle = "Load Any .MP4 Wallpaper";
        float textW = ImGui::CalcTextSize(dzTitle).x;
        ImGui::SetCursorPosX((cardW - textW) * 0.5f);
        ImGui::TextColored(ImVec4(0.95f, 0.92f, 1.0f, 1.0f), "%s", dzTitle);

        const char* dzSub = "Click to browse or drop .mp4 here";
        float subW = ImGui::CalcTextSize(dzSub).x;
        ImGui::SetCursorPosX((cardW - subW) * 0.5f);
        ImGui::TextColored(ImVec4(0.74f, 0.68f, 0.88f, 0.80f), "%s", dzSub);

        ImGui::Spacing();
        float dzBtnW = 148.0f * uiScale;
        ImGui::SetCursorPosX((cardW - dzBtnW) * 0.5f);
        if (theme::GlassButton("+ Browse .MP4", ImVec2(dzBtnW, frameH), true)) {
            OpenMediaFileDialog(st);
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
}

} // namespace dsr

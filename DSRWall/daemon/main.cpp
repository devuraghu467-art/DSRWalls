#include <windows.h>
#include <psapi.h>
#include <shellapi.h>
#include <algorithm>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../common/config.hpp"
#include "../common/ipc_protocol.hpp"
#include "../common/telemetry.hpp"
#include "../studio/studio_host.hpp"
#include "audio_engine.hpp"
#include "ipc_server.hpp"
#include "mf_decoder.hpp"
#include "power_manager.hpp"
#include "renderer.hpp"
#include "tray_icon.hpp"
#include "win32_host.hpp"

namespace fs = std::filesystem;

namespace {

void TrimWorkingSet() {
    SetProcessWorkingSetSizeEx(GetCurrentProcess(), static_cast<SIZE_T>(-1), static_cast<SIZE_T>(-1), 0);
    EmptyWorkingSet(GetCurrentProcess());
}

bool SendCliCommandToRunningInstance(const dsr::IpcRequestHeader& req, const std::string& payload = {}) {
    HANDLE hPipe = CreateFileW(dsr::kIpcPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hPipe == INVALID_HANDLE_VALUE) return false;

    dsr::IpcRequestHeader hdr = req;
    hdr.payloadBytes = static_cast<uint32_t>(payload.size());
    DWORD written = 0;
    WriteFile(hPipe, &hdr, sizeof(hdr), &written, nullptr);
    if (!payload.empty()) {
        WriteFile(hPipe, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr);
    }

    dsr::IpcResponse resp{};
    DWORD readBytes = 0;
    ReadFile(hPipe, &resp, sizeof(resp), &readBytes, nullptr);
    CloseHandle(hPipe);
    return true;
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, LPWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    bool hasCliAction = false;
    bool cliBackground = false;
    dsr::IpcRequestHeader cliReq{};
    std::wstring cliSetPath;
    uint32_t cliMonitor = 0;
    uint32_t cliResW = 0, cliResH = 0;
    int cliFps = -1;
    std::string cliProfile;
    bool cliQuit = false;
    bool cliNext = false;
    bool cliMuteToggle = false;
    bool cliReload = false;

    for (int i = 1; i < argc; ++i) {
        std::wstring arg = argv[i];
        if (arg == L"--background" || arg == L"--tray") {
            cliBackground = true;
        } else if (arg == L"--set" && i + 1 < argc) {
            cliSetPath = argv[++i];
            hasCliAction = true;
        } else if (arg == L"--monitor" && i + 1 < argc) {
            cliMonitor = static_cast<uint32_t>(_wtoi(argv[++i]));
        } else if (arg == L"--res" && i + 1 < argc) {
            std::wstring res = argv[++i];
            size_t xPos = res.find(L'x');
            if (xPos != std::wstring::npos) {
                cliResW = static_cast<uint32_t>(_wtoi(res.substr(0, xPos).c_str()));
                cliResH = static_cast<uint32_t>(_wtoi(res.substr(xPos + 1).c_str()));
            }
        } else if (arg == L"--fps" && i + 1 < argc) {
            cliFps = _wtoi(argv[++i]);
        } else if (arg == L"--profile" && i + 1 < argc) {
            cliProfile = dsr::WideToUtf8(argv[++i]);
            hasCliAction = true;
        } else if (arg == L"--next") {
            cliNext = true;
            hasCliAction = true;
        } else if (arg == L"--mute") {
            cliMuteToggle = true;
            hasCliAction = true;
        } else if (arg == L"--reload") {
            cliReload = true;
            hasCliAction = true;
        } else if (arg == L"--quit") {
            cliQuit = true;
            hasCliAction = true;
        }
    }
    if (argv) LocalFree(argv);

    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\DSRWallAppMutex");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        // Forward CLI commands or open Studio UI in the already-running DSRWall.exe instance
        if (cliQuit) {
            cliReq.command = dsr::IpcCommand::QuitDaemon;
            SendCliCommandToRunningInstance(cliReq);
        } else if (!cliSetPath.empty()) {
            cliReq.command = dsr::IpcCommand::SetWallpaper;
            cliReq.monitorIndex = cliMonitor;
            SendCliCommandToRunningInstance(cliReq, dsr::WideToUtf8(cliSetPath));
        } else if (cliNext) {
            cliReq.command = dsr::IpcCommand::NextWallpaper;
            SendCliCommandToRunningInstance(cliReq);
        } else if (cliMuteToggle) {
            cliReq.command = dsr::IpcCommand::ToggleMute;
            SendCliCommandToRunningInstance(cliReq);
        } else if (cliProfile == "boost") {
            cliReq.command = dsr::IpcCommand::ToggleBoost;
            SendCliCommandToRunningInstance(cliReq);
        } else if (cliReload || hasCliAction) {
            cliReq.command = dsr::IpcCommand::ReloadConfig;
            SendCliCommandToRunningInstance(cliReq);
        } else if (!cliBackground) {
            cliReq.command = dsr::IpcCommand::OpenStudio;
            SendCliCommandToRunningInstance(cliReq);
        }
        if (hMutex) CloseHandle(hMutex);
        CoUninitialize();
        return 0;
    }

    if (cliQuit) {
        if (hMutex) CloseHandle(hMutex);
        CoUninitialize();
        return 0;
    }

    dsr::DSRConfig cfg;
    dsr::LoadConfig(cfg);

    // Hold-Shift Safe Mode on launch bypasses corrupt last wallpaper cleanly
    bool safeMode = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    if (safeMode) {
        cfg.activeWallpaperId.clear();
    }

    // Apply startup CLI overrides if launched directly with flags
    if (!cliSetPath.empty()) {
        std::string utf8Path = dsr::WideToUtf8(cliSetPath);
        std::string id = dsr::MakeWallpaperId(utf8Path);
        auto it = std::find_if(cfg.library.begin(), cfg.library.end(), [&](const dsr::WallpaperItem& w) { return w.id == id; });
        if (it == cfg.library.end()) {
            dsr::WallpaperItem item;
            item.id = id;
            item.path = utf8Path;
            item.title = dsr::WideToUtf8(fs::path(cliSetPath).stem().wstring());
            if (cliResW > 0 && cliResH > 0) {
                item.display.resPreset = dsr::ResolutionPreset::Custom;
                item.display.customWidth = cliResW;
                item.display.customHeight = cliResH;
            }
            if (cliFps >= 0) item.display.targetFps = static_cast<uint32_t>(cliFps);
            cfg.library.push_back(item);
        } else {
            if (cliResW > 0 && cliResH > 0) {
                it->display.resPreset = dsr::ResolutionPreset::Custom;
                it->display.customWidth = cliResW;
                it->display.customHeight = cliResH;
            }
            if (cliFps >= 0) it->display.targetFps = static_cast<uint32_t>(cliFps);
        }
        cfg.activeWallpaperId = id;
        dsr::SaveConfig(cfg);
    }
    if (cliProfile == "boost") {
        cfg.power.performanceBoost = true;
    }

    std::mutex stateMutex;
    bool running = true;
    bool manualPause = false;
    bool needsReload = true;
    bool needsMonitorRebuild = false;
    bool openStudioRequested = !cliBackground && !hasCliAction;
    bool syncStudioConfig = false;

    dsr::Win32DesktopHost host;
    dsr::WallpaperRenderer renderer;
    dsr::PowerManager powerMgr;
    dsr::AudioEngine audioEngine;
    dsr::TrayAndHotkeyManager tray;
    dsr::IpcServer ipcServer;
    dsr::StudioHost studio;
    std::vector<std::unique_ptr<dsr::MFZeroCopyDecoder>> decoders;
    dsr::TelemetrySnapshot latestTelemetry{};

    dsr::Win32DesktopHost::Callbacks hostCb;
    hostCb.onDisplayChanged = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        needsMonitorRebuild = true;
    };
    hostCb.onThemeChanged = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        if (cfg.automation.syncWithWindowsTheme) {
            bool dark = dsr::PowerManager::IsWindowsDarkMode();
            const std::string& targetId = dark ? cfg.automation.darkThemeWallpaperId : cfg.automation.lightThemeWallpaperId;
            if (!targetId.empty() && targetId != cfg.activeWallpaperId) {
                cfg.activeWallpaperId = targetId;
                needsReload = true;
                syncStudioConfig = true;
            }
        }
    };

    if (!host.Initialize(hInst, hostCb)) {
        if (hMutex) CloseHandle(hMutex);
        CoUninitialize();
        return 1;
    }
    if (!renderer.Initialize(host.GetHwnd(), host.GetVirtualDesktopRect())) {
        host.Shutdown();
        if (hMutex) CloseHandle(hMutex);
        CoUninitialize();
        return 1;
    }

    auto findActiveItem = [&]() -> dsr::WallpaperItem* {
        for (auto& w : cfg.library) {
            if (w.id == cfg.activeWallpaperId) return &w;
        }
        return cfg.library.empty() ? nullptr : &cfg.library[0];
    };

    auto cycleNextWallpaper = [&]() {
        if (cfg.library.empty()) return;
        size_t idx = 0;
        for (size_t i = 0; i < cfg.library.size(); ++i) {
            if (cfg.library[i].id == cfg.activeWallpaperId) {
                idx = (i + 1) % cfg.library.size();
                break;
            }
        }
        cfg.activeWallpaperId = cfg.library[idx].id;
        dsr::SaveConfig(cfg);
        needsReload = true;
        syncStudioConfig = true;
    };

    dsr::StudioHost::Callbacks studioCb;
    studioCb.onApplyConfig = [&](const dsr::DSRConfig& updatedCfg) {
        std::lock_guard<std::mutex> lk(stateMutex);
        cfg = updatedCfg;
        tray.UpdateHotkeys(cfg);
        needsReload = true;
    };
    studioCb.onNextWallpaper = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        cycleNextWallpaper();
    };
    studioCb.onTrimMemory = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        TrimWorkingSet();
        renderer.QueryMemoryTelemetry(latestTelemetry);
    };

    dsr::TrayAndHotkeyManager::Callbacks trayCb;
    trayCb.onOpenStudio = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        openStudioRequested = true;
    };
    trayCb.onNextWallpaper = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        cycleNextWallpaper();
    };
    trayCb.onToggleMute = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        cfg.audio.mutedByDefault = !cfg.audio.mutedByDefault;
        dsr::SaveConfig(cfg);
        syncStudioConfig = true;
    };
    trayCb.onToggleBoost = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        cfg.power.performanceBoost = !cfg.power.performanceBoost;
        dsr::SaveConfig(cfg);
        syncStudioConfig = true;
    };
    trayCb.onTogglePauseOnGame = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        cfg.power.pauseWhenGameRunning = !cfg.power.pauseWhenGameRunning;
        dsr::SaveConfig(cfg);
        syncStudioConfig = true;
    };
    trayCb.onTogglePause = [&]() {
        std::lock_guard<std::mutex> lk(stateMutex);
        manualPause = !manualPause;
    };
    trayCb.onQuit = [&]() { running = false; };
    tray.Initialize(hInst, cfg, trayCb);

    ipcServer.Start([&](const dsr::IpcRequestHeader& req, const std::string& payload) -> dsr::IpcResponse {
        std::lock_guard<std::mutex> lk(stateMutex);
        dsr::IpcResponse resp{};
        switch (req.command) {
        case dsr::IpcCommand::Ping:
        case dsr::IpcCommand::GetTelemetry:
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::ReloadConfig:
            dsr::LoadConfig(cfg);
            tray.UpdateHotkeys(cfg);
            needsReload = true;
            syncStudioConfig = true;
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::SetWallpaper:
            if (!payload.empty()) {
                std::string id = dsr::MakeWallpaperId(payload);
                auto it = std::find_if(cfg.library.begin(), cfg.library.end(), [&](const dsr::WallpaperItem& w) { return w.id == id; });
                if (it == cfg.library.end()) {
                    dsr::WallpaperItem item;
                    item.id = id;
                    item.path = payload;
                    item.title = dsr::WideToUtf8(fs::path(dsr::Utf8ToWide(payload)).stem().wstring());
                    cfg.library.push_back(item);
                }
                cfg.activeWallpaperId = id;
                dsr::SaveConfig(cfg);
                needsReload = true;
                syncStudioConfig = true;
            }
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::NextWallpaper:
            cycleNextWallpaper();
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::ToggleMute:
            cfg.audio.mutedByDefault = !cfg.audio.mutedByDefault;
            dsr::SaveConfig(cfg);
            syncStudioConfig = true;
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::ToggleBoost:
            cfg.power.performanceBoost = !cfg.power.performanceBoost;
            dsr::SaveConfig(cfg);
            syncStudioConfig = true;
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::SetPause:
            manualPause = (req.paramU32 != 0);
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::SeekMs:
            if (!decoders.empty() && decoders[0]) {
                decoders[0]->SeekMs(req.paramU64);
            }
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::TrimWorkingSet:
            TrimWorkingSet();
            renderer.QueryMemoryTelemetry(latestTelemetry);
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::OpenStudio:
            openStudioRequested = true;
            resp.telemetry = latestTelemetry;
            break;
        case dsr::IpcCommand::QuitDaemon:
            running = false;
            break;
        }
        return resp;
    });

    if (cfg.automation.cycleOnStartup && cfg.library.size() > 1) {
        cycleNextWallpaper();
    }

    TrimWorkingSet();

    LARGE_INTEGER freq{}, lastTick{};
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&lastTick);
    ULONGLONG lastPlaylistTick = GetTickCount64();

    MSG msg{};
    while (running) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) running = false;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (!running) break;

        // Handle Studio open/close on main UI thread (0 MB UI memory when closed to tray)
        bool wantOpenStudio = false;
        dsr::DSRConfig cfgSnapshotForStudio;
        bool needSyncStudio = false;
        {
            std::lock_guard<std::mutex> lk(stateMutex);
            if (openStudioRequested) {
                openStudioRequested = false;
                wantOpenStudio = true;
                cfgSnapshotForStudio = cfg;
            }
            if (syncStudioConfig) {
                syncStudioConfig = false;
                needSyncStudio = true;
                cfgSnapshotForStudio = cfg;
            }
        }
        if (wantOpenStudio) {
            studio.Open(hInst, cfgSnapshotForStudio, studioCb);
        } else if (needSyncStudio && studio.IsOpen()) {
            studio.SyncConfigFromEngine(cfgSnapshotForStudio);
        }

        if (studio.CloseRequested()) {
            studio.Shutdown();
            TrimWorkingSet();
        }

        LARGE_INTEGER nowTick{};
        QueryPerformanceCounter(&nowTick);
        double dtSec = static_cast<double>(nowTick.QuadPart - lastTick.QuadPart) / static_cast<double>(freq.QuadPart);
        dtSec = (std::clamp)(dtSec, 0.0005, 0.1);
        lastTick = nowTick;

        uint32_t paceFps = 30;
        dsr::TelemetrySnapshot telemetryCopy{};
        {
            std::lock_guard<std::mutex> lk(stateMutex);

            if (renderer.NeedsDeviceReset()) {
                for (auto& d : decoders) d.reset();
                decoders.clear();
                renderer.Shutdown();
                renderer.Initialize(host.GetHwnd(), host.GetVirtualDesktopRect());
                needsReload = true;
            }

            if (needsMonitorRebuild) {
                renderer.RebuildMonitorTargets(host.GetHwnd(), host.GetVirtualDesktopRect(), cfg);
                needsMonitorRebuild = false;
                needsReload = true;
            }

            if (cfg.automation.playlistEnabled && cfg.library.size() > 1) {
                ULONGLONG nowMs = GetTickCount64();
                ULONGLONG intervalMs = static_cast<ULONGLONG>((std::max)(1u, cfg.automation.cycleIntervalMinutes)) * 60000ULL;
                if (nowMs - lastPlaylistTick >= intervalMs) {
                    lastPlaylistTick = nowMs;
                    cycleNextWallpaper();
                }
            }
            if (cfg.automation.dayNightSchedule) {
                bool night = dsr::PowerManager::IsNightTime(cfg.automation.dayStartHour, cfg.automation.nightStartHour);
                const std::string& schedId = night ? cfg.automation.nightWallpaperId : cfg.automation.dayWallpaperId;
                if (!schedId.empty() && schedId != cfg.activeWallpaperId) {
                    cfg.activeWallpaperId = schedId;
                    needsReload = true;
                    syncStudioConfig = true;
                }
            }

            dsr::WallpaperItem* item = findActiveItem();

            if (needsReload) {
                needsReload = false;
                size_t neededDecoders = (cfg.multiMonitorMode == dsr::MultiMonitorMode::Independent)
                    ? (std::max)(1u, renderer.GetMonitorCount()) : 1u;

                decoders.resize(neededDecoders);
                for (size_t i = 0; i < neededDecoders; ++i) {
                    if (!decoders[i]) {
                        decoders[i] = std::make_unique<dsr::MFZeroCopyDecoder>();
                        decoders[i]->Initialize(renderer.GetDevice());
                    }
                    const dsr::WallpaperItem* target = item;
                    if (cfg.multiMonitorMode == dsr::MultiMonitorMode::Independent) {
                        for (const auto& mb : cfg.monitorBindings) {
                            if (mb.monitorIndex == i) {
                                for (const auto& w : cfg.library) {
                                    if (w.id == mb.wallpaperId) { target = &w; break; }
                                }
                            }
                        }
                    }
                    if (target && !target->path.empty()) {
                        std::wstring wp = dsr::Utf8ToWide(target->path);
                        if (decoders[i]->GetCurrentPath() != wp) {
                            decoders[i]->OpenMedia(wp, target->trimStartMs, target->trimEndMs, target->loopMode);
                        } else {
                            decoders[i]->SetTrim(target->trimStartMs, target->trimEndMs, target->loopMode);
                        }
                    } else {
                        decoders[i]->CloseMedia();
                    }
                }
                if (!studio.IsOpen()) {
                    TrimWorkingSet();
                }
            }

            float reqScale = item ? item->display.renderScale : 1.0f;
            dsr::EffectivePowerState pwr = powerMgr.Evaluate(cfg, reqScale);
            bool effectivePause = manualPause || pwr.shouldPause;

            bool reactiveWanted = item && item->visuals.audioReactive && !cfg.power.performanceBoost && !effectivePause;
            audioEngine.SetAudioReactiveEnabled(reactiveWanted);
            float audioEnergy = reactiveWanted ? audioEngine.GetBassEnergy() : 0.0f;

            tray.UpdateState(cfg.audio.mutedByDefault, cfg.power.performanceBoost, effectivePause, cfg.power.pauseWhenGameRunning);

            if (!effectivePause && item) {
                renderer.RenderFrame(cfg, item, decoders, pwr, audioEnergy, dtSec);
            }

            if (effectivePause) {
                paceFps = pwr.gameRunning ? 2 : 10;
            } else {
                uint32_t userFps = item ? item->display.targetFps : 0;
                uint32_t baseFps = (userFps == 0) ? renderer.GetPrimaryRefreshHz() : userFps;
                paceFps = (pwr.effectiveFpsCap > 0) ? (std::min)(baseFps, pwr.effectiveFpsCap) : baseFps;
            }

            renderer.QueryMemoryTelemetry(latestTelemetry);
            latestTelemetry.targetFps = static_cast<float>(paceFps);
            latestTelemetry.alwaysOn = cfg.power.alwaysOnDefault ? 1 : 0;
            latestTelemetry.performanceBoost = cfg.power.performanceBoost ? 1 : 0;
            latestTelemetry.onBattery = pwr.onBattery ? 1 : 0;
            latestTelemetry.batteryPercent = pwr.batteryPercent;
            latestTelemetry.paused = effectivePause ? 1 : 0;
            latestTelemetry.gamePaused = pwr.gameRunning ? 1 : 0;
            latestTelemetry.muted = cfg.audio.mutedByDefault ? 1 : 0;
            latestTelemetry.audioReactiveActive = reactiveWanted ? 1 : 0;
            latestTelemetry.currentAudioEnergy = audioEnergy;
            strncpy_s(latestTelemetry.winHostMode, host.GetHostModeName().c_str(), _TRUNCATE);

            if (!decoders.empty() && decoders[0] && decoders[0]->IsOpen()) {
                latestTelemetry.sourceWidth = decoders[0]->GetSourceWidth();
                latestTelemetry.sourceHeight = decoders[0]->GetSourceHeight();
                latestTelemetry.hardwareDecode = decoders[0]->IsHardwareDecoded() ? 1 : 0;
                latestTelemetry.positionMs = decoders[0]->GetPositionMs();
                latestTelemetry.durationMs = decoders[0]->GetDurationMs();
                latestTelemetry.bitrateKbps = decoders[0]->GetBitrateKbps();
                strncpy_s(latestTelemetry.codecName, decoders[0]->GetCodecName().c_str(), _TRUNCATE);
                std::string eff = dsr::ComputeEfficiencyRating(
                    latestTelemetry.sourceWidth,
                    latestTelemetry.sourceHeight,
                    static_cast<uint32_t>(decoders[0]->GetSourceFps()),
                    latestTelemetry.bitrateKbps,
                    latestTelemetry.codecName);
                strncpy_s(latestTelemetry.efficiencyRating, eff.c_str(), _TRUNCATE);
            }
            if (item) {
                strncpy_s(latestTelemetry.activeWallpaperPath, item->path.c_str(), _TRUNCATE);
            }
            telemetryCopy = latestTelemetry;
        }

        if (studio.IsOpen()) {
            studio.RenderFrame(telemetryCopy);
            // Smooth 60 FPS for Studio Liquid Glass animations while open;
            // drops right back to Eco Cool 30 FPS when Studio is closed to tray.
            paceFps = (std::max)(paceFps, 60u);
        }

        renderer.WaitForNextPacedTick(paceFps);
    }

    studio.Shutdown();
    ipcServer.Stop();
    audioEngine.SetAudioReactiveEnabled(false);
    decoders.clear();
    tray.Shutdown();
    renderer.Shutdown();
    host.Shutdown();
    if (hMutex) CloseHandle(hMutex);
    CoUninitialize();
    return 0;
}

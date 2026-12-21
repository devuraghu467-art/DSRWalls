#pragma once
#include <cstdint>
#include "telemetry.hpp"

namespace dsr {

inline constexpr wchar_t kIpcPipeName[] = L"\\\\.\\pipe\\DSRWallIPC_v1";
inline constexpr uint32_t kIpcMagic = 0x44535257; // 'DSRW'

enum class IpcCommand : uint32_t {
    Ping = 1,
    ReloadConfig = 2,
    SetWallpaper = 3,
    NextWallpaper = 4,
    ToggleMute = 5,
    ToggleBoost = 6,
    SetPause = 7,
    SeekMs = 8,
    GetTelemetry = 9,
    TrimWorkingSet = 10,
    OpenStudio = 11,
    TogglePauseOnGame = 12,
    QuitDaemon = 99
};

#pragma pack(push, 1)
struct IpcRequestHeader {
    uint32_t magic = kIpcMagic;
    IpcCommand command = IpcCommand::Ping;
    uint32_t monitorIndex = 0;
    uint32_t paramU32 = 0;
    uint64_t paramU64 = 0;
    uint32_t payloadBytes = 0;
};

struct IpcResponse {
    uint32_t magic = kIpcMagic;
    uint32_t ok = 1;
    TelemetrySnapshot telemetry{};
};
#pragma pack(pop)

} // namespace dsr

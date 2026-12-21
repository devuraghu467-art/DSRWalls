#include "ipc_client.hpp"
#include <windows.h>

namespace dsr {

bool IpcClient::IsEngineRunning() {
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\DSRWallEngineMutex");
    if (h) {
        CloseHandle(h);
        return true;
    }
    return false;
}

bool IpcClient::SendCommand(IpcCommand cmd, TelemetrySnapshot* outTelemetry,
    uint32_t paramU32, uint64_t paramU64, const std::string& payload) {

    HANDLE hPipe = CreateFileW(
        kIpcPipeName,
        GENERIC_READ | GENERIC_WRITE,
        0,
        nullptr,
        OPEN_EXISTING,
        0,
        nullptr
    );
    if (hPipe == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_PIPE_BUSY) {
            if (!WaitNamedPipeW(kIpcPipeName, 300)) return false;
            hPipe = CreateFileW(kIpcPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        }
        if (hPipe == INVALID_HANDLE_VALUE) return false;
    }

    IpcRequestHeader req{};
    req.command = cmd;
    req.paramU32 = paramU32;
    req.paramU64 = paramU64;
    req.payloadBytes = static_cast<uint32_t>(payload.size());

    DWORD written = 0;
    bool okWrite = (WriteFile(hPipe, &req, sizeof(req), &written, nullptr) != FALSE) && (written == sizeof(req));
    if (okWrite && !payload.empty()) {
        okWrite = (WriteFile(hPipe, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr) != FALSE) &&
                  (written == static_cast<DWORD>(payload.size()));
    }

    bool okRead = false;
    IpcResponse resp{};
    if (okWrite) {
        DWORD readBytes = 0;
        okRead = (ReadFile(hPipe, &resp, sizeof(resp), &readBytes, nullptr) != FALSE) &&
                 (readBytes == sizeof(resp)) && (resp.magic == kIpcMagic);
        if (okRead && outTelemetry) {
            *outTelemetry = resp.telemetry;
        }
    }

    CloseHandle(hPipe);
    return okWrite && okRead;
}

} // namespace dsr

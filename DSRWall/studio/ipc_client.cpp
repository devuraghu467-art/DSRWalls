#include "ipc_client.hpp"
#include "../common/config.hpp"
#include <windows.h>
#include <filesystem>

namespace fs = std::filesystem;

namespace dsr {

bool IpcClient::IsDaemonConnected() {
    HANDLE hPipe = CreateFileW(kIpcPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hPipe == INVALID_HANDLE_VALUE) return false;
    CloseHandle(hPipe);
    return true;
}

bool IpcClient::EnsureDaemonRunning() {
    if (IsDaemonConnected()) return true;

    fs::path daemonPath = fs::path(GetExeDirectory()) / L"DSRWallDaemon.exe";
    if (!fs::exists(daemonPath)) return false;

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::wstring cmd = L"\"" + daemonPath.wstring() + L"\"";
    if (CreateProcessW(daemonPath.c_str(), cmd.data(), nullptr, nullptr, FALSE,
        DETACHED_PROCESS | CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        for (int i = 0; i < 20; ++i) {
            Sleep(50);
            if (IsDaemonConnected()) return true;
        }
    }
    return false;
}

bool IpcClient::SendCommand(IpcCommand cmd, TelemetrySnapshot* outTelemetry,
                            uint32_t monitorIdx, uint32_t paramU32,
                            uint64_t paramU64, const std::string& payload) {
    HANDLE hPipe = CreateFileW(kIpcPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
    if (hPipe == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_PIPE_BUSY) {
            if (!WaitNamedPipeW(kIpcPipeName, 300)) return false;
            hPipe = CreateFileW(kIpcPipeName, GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        }
        if (hPipe == INVALID_HANDLE_VALUE) return false;
    }

    IpcRequestHeader req{};
    req.magic = kIpcMagic;
    req.command = cmd;
    req.monitorIndex = monitorIdx;
    req.paramU32 = paramU32;
    req.paramU64 = paramU64;
    req.payloadBytes = static_cast<uint32_t>(payload.size());

    DWORD written = 0;
    BOOL ok = WriteFile(hPipe, &req, sizeof(req), &written, nullptr);
    if (ok && !payload.empty()) {
        ok = WriteFile(hPipe, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr);
    }

    IpcResponse resp{};
    DWORD readBytes = 0;
    if (ok && ReadFile(hPipe, &resp, sizeof(resp), &readBytes, nullptr) && readBytes == sizeof(resp)) {
        if (outTelemetry) *outTelemetry = resp.telemetry;
        CloseHandle(hPipe);
        return resp.ok != 0;
    }

    CloseHandle(hPipe);
    return false;
}

bool IpcClient::ReloadConfig(TelemetrySnapshot* outTelemetry) {
    return SendCommand(IpcCommand::ReloadConfig, outTelemetry);
}

bool IpcClient::FetchTelemetry(TelemetrySnapshot& outTelemetry) {
    return SendCommand(IpcCommand::GetTelemetry, &outTelemetry);
}

} // namespace dsr

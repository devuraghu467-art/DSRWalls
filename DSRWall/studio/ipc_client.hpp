#pragma once
#include <string>
#include "../common/ipc_protocol.hpp"
#include "../common/telemetry.hpp"

namespace dsr {

class IpcClient {
public:
    bool EnsureDaemonRunning();
    bool IsDaemonConnected();

    bool SendCommand(IpcCommand cmd, TelemetrySnapshot* outTelemetry = nullptr,
                     uint32_t monitorIdx = 0, uint32_t paramU32 = 0,
                     uint64_t paramU64 = 0, const std::string& payload = {});

    bool ReloadConfig(TelemetrySnapshot* outTelemetry = nullptr);
    bool FetchTelemetry(TelemetrySnapshot& outTelemetry);
};

} // namespace dsr

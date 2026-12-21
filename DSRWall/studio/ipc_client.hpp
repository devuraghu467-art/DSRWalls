#pragma once
#include <string>
#include "../common/ipc_protocol.hpp"

namespace dsr {

class IpcClient {
public:
    static bool IsEngineRunning();
    static bool SendCommand(IpcCommand cmd, TelemetrySnapshot* outTelemetry = nullptr,
        uint32_t paramU32 = 0, uint64_t paramU64 = 0, const std::string& payload = {});
};

} // namespace dsr

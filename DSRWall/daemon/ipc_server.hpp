#pragma once
#include <windows.h>
#include <atomic>
#include <functional>
#include <string>
#include <thread>
#include "../common/ipc_protocol.hpp"

namespace dsr {

class IpcServer {
public:
    using HandlerFn = std::function<IpcResponse(const IpcRequestHeader&, const std::string& payload)>;

    ~IpcServer();
    bool Start(HandlerFn handler);
    void Stop();

private:
    void ServerLoop();

    HandlerFn m_handler;
    std::atomic<bool> m_running{ false };
    HANDLE m_stopEvent = nullptr;
    std::thread m_thread;
};

} // namespace dsr

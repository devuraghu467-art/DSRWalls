#include "ipc_server.hpp"
#include <vector>

namespace dsr {

IpcServer::~IpcServer() {
    Stop();
}

bool IpcServer::Start(HandlerFn handler) {
    m_handler = std::move(handler);
    m_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    m_running.store(true);
    m_thread = std::thread(&IpcServer::ServerLoop, this);
    return true;
}

void IpcServer::Stop() {
    m_running.store(false);
    if (m_stopEvent) SetEvent(m_stopEvent);
    if (m_thread.joinable()) m_thread.join();
    if (m_stopEvent) {
        CloseHandle(m_stopEvent);
        m_stopEvent = nullptr;
    }
}

void IpcServer::ServerLoop() {
    while (m_running.load()) {
        HANDLE hPipe = CreateNamedPipeW(
            kIpcPipeName,
            PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED,
            PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
            4,
            sizeof(IpcResponse) + 1024,
            sizeof(IpcRequestHeader) + 4096,
            0,
            nullptr
        );
        if (hPipe == INVALID_HANDLE_VALUE) {
            Sleep(100);
            continue;
        }

        OVERLAPPED ov{};
        ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        BOOL connected = ConnectNamedPipe(hPipe, &ov);
        if (!connected) {
            DWORD err = GetLastError();
            if (err == ERROR_IO_PENDING) {
                HANDLE waits[2] = { ov.hEvent, m_stopEvent };
                DWORD wr = WaitForMultipleObjects(2, waits, FALSE, INFINITE);
                if (wr != WAIT_OBJECT_0) {
                    CancelIo(hPipe);
                    CloseHandle(ov.hEvent);
                    CloseHandle(hPipe);
                    break;
                }
                connected = TRUE;
            } else if (err == ERROR_PIPE_CONNECTED) {
                connected = TRUE;
            }
        }
        CloseHandle(ov.hEvent);

        if (connected && m_running.load()) {
            IpcRequestHeader req{};
            DWORD readBytes = 0;
            if (ReadFile(hPipe, &req, sizeof(req), &readBytes, nullptr) &&
                readBytes == sizeof(req) && req.magic == kIpcMagic) {

                std::string payload;
                if (req.payloadBytes > 0 && req.payloadBytes <= 65536) {
                    payload.resize(req.payloadBytes);
                    DWORD totalRead = 0;
                    while (totalRead < req.payloadBytes) {
                        DWORD chunk = 0;
                        if (!ReadFile(hPipe, payload.data() + totalRead, req.payloadBytes - totalRead, &chunk, nullptr) || chunk == 0)
                            break;
                        totalRead += chunk;
                    }
                }

                IpcResponse resp = m_handler ? m_handler(req, payload) : IpcResponse{};
                DWORD written = 0;
                WriteFile(hPipe, &resp, sizeof(resp), &written, nullptr);
                FlushFileBuffers(hPipe);
            }
        }

        DisconnectNamedPipe(hPipe);
        CloseHandle(hPipe);
    }
}

} // namespace dsr

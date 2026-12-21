#pragma once
#include <windows.h>
#include <atomic>
#include <thread>

namespace dsr {

class AudioEngine {
public:
    AudioEngine() = default;
    ~AudioEngine();

    // Strictly allocates WASAPI loopback + FFT thread ONLY when enabled == true;
    // completely frees all buffers and thread when disabled == false (0 KB overhead).
    void SetAudioReactiveEnabled(bool enabled);
    bool IsAudioReactiveEnabled() const { return m_reactiveEnabled.load(); }
    float GetBassEnergy() const { return m_bassEnergy.load(); }

    // Checks if other apps are actively playing audio (for Auto-Ducking)
    bool IsOtherAppPlayingAudio();

private:
    void CaptureLoop();

    std::atomic<bool> m_reactiveEnabled{ false };
    std::atomic<bool> m_stopRequested{ false };
    std::atomic<float> m_bassEnergy{ 0.0f };
    std::thread m_thread;
    HANDLE m_stopEvent = nullptr;

    ULONGLONG m_lastDuckQueryTick = 0;
    bool m_cachedOtherAudio = false;
};

} // namespace dsr

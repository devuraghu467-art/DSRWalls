#include "audio_engine.hpp"
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <audiopolicy.h>
#include <avrt.h>
#include <cmath>
#include <vector>
#include <algorithm>

namespace dsr {

AudioEngine::~AudioEngine() {
    SetAudioReactiveEnabled(false);
}

void AudioEngine::SetAudioReactiveEnabled(bool enabled) {
    if (enabled == m_reactiveEnabled.load()) return;

    if (!enabled) {
        m_stopRequested.store(true);
        if (m_stopEvent) SetEvent(m_stopEvent);
        if (m_thread.joinable()) m_thread.join();
        if (m_stopEvent) {
            CloseHandle(m_stopEvent);
            m_stopEvent = nullptr;
        }
        m_bassEnergy.store(0.0f);
        m_reactiveEnabled.store(false);
        return;
    }

    m_stopRequested.store(false);
    m_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    m_reactiveEnabled.store(true);
    m_thread = std::thread(&AudioEngine::CaptureLoop, this);
}

void AudioEngine::CaptureLoop() {
    HRESULT hrCo = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    DWORD taskIdx = 0;
    HANDLE hMm = AvSetMmThreadCharacteristicsW(L"Audio", &taskIdx);

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioCaptureClient* capture = nullptr;
    WAVEFORMATEX* pwfx = nullptr;

    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
        SUCCEEDED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client))) &&
        SUCCEEDED(client->GetMixFormat(&pwfx))) {

        REFERENCE_TIME hnsRequested = 200000; // 20 ms
        if (SUCCEEDED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
            hnsRequested, 0, pwfx, nullptr)) &&
            SUCCEEDED(client->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&capture))) &&
            SUCCEEDED(client->Start())) {

            // Lightweight single-pole low-pass + RMS bass energy envelope (zero heavy FFT heap churn)
            float lpState = 0.0f;
            float smoothEnergy = 0.0f;
            const float sampleRate = static_cast<float>(pwfx->nSamplesPerSec);
            const float dt = 1.0f / (std::max)(sampleRate, 8000.0f);
            const float rc = 1.0f / (2.0f * 3.14159265f * 150.0f); // 150 Hz bass cutoff
            const float alpha = dt / (rc + dt);
            const int channels = pwfx->nChannels;
            static constexpr GUID kSubTypeIeeeFloat = {
                0x00000003u, 0x0000u, 0x0010u, { 0x80u, 0x00u, 0x00u, 0xAAu, 0x00u, 0x38u, 0x9Bu, 0x71u }
            };
            const bool isFloat = (pwfx->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) ||
                (pwfx->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
                 IsEqualGUID(reinterpret_cast<WAVEFORMATEXTENSIBLE*>(pwfx)->SubFormat, kSubTypeIeeeFloat) != 0);

            while (!m_stopRequested.load()) {
                if (WaitForSingleObject(m_stopEvent, 16) == WAIT_OBJECT_0) break;

                UINT32 packetLength = 0;
                while (SUCCEEDED(capture->GetNextPacketSize(&packetLength)) && packetLength > 0) {
                    BYTE* pData = nullptr;
                    UINT32 numFrames = 0;
                    DWORD flags = 0;
                    if (FAILED(capture->GetBuffer(&pData, &numFrames, &flags, nullptr, nullptr))) break;

                    double sumSq = 0.0;
                    if (!(flags & AUDCLNT_BUFFERFLAGS_SILENT) && pData && numFrames > 0) {
                        if (isFloat) {
                            const float* fData = reinterpret_cast<const float*>(pData);
                            for (UINT32 i = 0; i < numFrames; ++i) {
                                float mono = 0.0f;
                                for (int c = 0; c < channels; ++c) mono += fData[i * channels + c];
                                mono /= static_cast<float>((std::max)(channels, 1));
                                lpState += alpha * (mono - lpState);
                                sumSq += static_cast<double>(lpState) * lpState;
                            }
                        } else if (pwfx->wBitsPerSample == 16) {
                            const int16_t* sData = reinterpret_cast<const int16_t*>(pData);
                            for (UINT32 i = 0; i < numFrames; ++i) {
                                float mono = 0.0f;
                                for (int c = 0; c < channels; ++c) mono += sData[i * channels + c] / 32768.0f;
                                mono /= static_cast<float>((std::max)(channels, 1));
                                lpState += alpha * (mono - lpState);
                                sumSq += static_cast<double>(lpState) * lpState;
                            }
                        }
                    }

                    float rms = numFrames > 0 ? static_cast<float>(std::sqrt(sumSq / numFrames)) : 0.0f;
                    float target = (std::min)(rms * 3.8f, 1.0f);
                    float rate = (target > smoothEnergy) ? 0.35f : 0.10f;
                    smoothEnergy += (target - smoothEnergy) * rate;
                    m_bassEnergy.store(smoothEnergy);

                    capture->ReleaseBuffer(numFrames);
                }
            }
            client->Stop();
        }
    }

    if (pwfx) CoTaskMemFree(pwfx);
    if (capture) capture->Release();
    if (client) client->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();
    if (hMm) AvRevertMmThreadCharacteristics(hMm);
    if (SUCCEEDED(hrCo)) CoUninitialize();
}

bool AudioEngine::IsOtherAppPlayingAudio() {
    ULONGLONG now = GetTickCount64();
    if (now - m_lastDuckQueryTick < 400) return m_cachedOtherAudio;
    m_lastDuckQueryTick = now;

    bool activeFound = false;
    DWORD selfPid = GetCurrentProcessId();

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioSessionManager2* mgr = nullptr;
    IAudioSessionEnumerator* sessionEnum = nullptr;

    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device)) &&
        SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&mgr))) &&
        SUCCEEDED(mgr->GetSessionEnumerator(&sessionEnum))) {

        int count = 0;
        if (SUCCEEDED(sessionEnum->GetCount(&count))) {
            for (int i = 0; i < count; ++i) {
                IAudioSessionControl* ctrl = nullptr;
                IAudioSessionControl2* ctrl2 = nullptr;
                if (SUCCEEDED(sessionEnum->GetSession(i, &ctrl)) && ctrl) {
                    AudioSessionState state = AudioSessionStateInactive;
                    if (SUCCEEDED(ctrl->GetState(&state)) && state == AudioSessionStateActive) {
                        if (SUCCEEDED(ctrl->QueryInterface(__uuidof(IAudioSessionControl2), reinterpret_cast<void**>(&ctrl2))) && ctrl2) {
                            DWORD pid = 0;
                            ctrl2->GetProcessId(&pid);
                            if (pid != 0 && pid != selfPid) {
                                activeFound = true;
                            }
                            ctrl2->Release();
                        }
                    }
                    ctrl->Release();
                }
                if (activeFound) break;
            }
        }
    }

    if (sessionEnum) sessionEnum->Release();
    if (mgr) mgr->Release();
    if (device) device->Release();
    if (enumerator) enumerator->Release();

    m_cachedOtherAudio = activeFound;
    return activeFound;
}

} // namespace dsr

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

class SpotifyController {
public:
    SpotifyController();
    ~SpotifyController();
    SpotifyController(const SpotifyController&) = delete;
    SpotifyController& operator=(const SpotifyController&) = delete;

    void Start();
    void Stop();
    void Update(float dt);

    bool IsRunning() const { return m_running; }
    bool IsPlaying() const { return m_playing; }
    const std::string& Title() const { return m_title; }
    const std::string& Artist() const { return m_artist; }

    double PositionSec() const { return m_positionSec; }
    double DurationSec() const { return m_durationSec; }
    float CoverAspect() const { return m_coverAspect; }

    float Volume() const { return m_volume; }
    bool Muted() const { return m_muted; }
    bool HasAudioSession() const { return m_hasSession; }

    ID3D11ShaderResourceView* CoverSRV(ID3D11Device* device);

    void PlayPause();
    void Next();
    void Previous();
    void SeekSeconds(double seconds);
    void SetVolume(float volume01);
    void ToggleMute();

private:
    struct SharedState {
        std::mutex mutex;
        bool running = false;
        bool playing = false;
        bool hasSession = false;
        bool muted = false;
        float volume = 1.0f;
        double positionSec = 0.0;
        double durationSec = 0.0;
        std::string title;
        std::string artist;
        std::vector<uint8_t> coverRgba;
        uint32_t coverW = 0;
        uint32_t coverH = 0;
        bool coverDirty = false;
    };

    void WorkerLoop();
    void SendMediaCommand(UINT appCommand, WORD fallbackVk);

    SharedState m_shared;
    std::thread m_worker;
    std::atomic<bool> m_stopFlag{false};
    std::atomic<double> m_pendingSeekSec{-1.0};
    std::atomic<bool> m_forceRefresh{false};

    HWND m_hwnd = nullptr;
    bool m_running = false;
    bool m_playing = false;
    bool m_hasSession = false;
    bool m_muted = false;
    float m_volume = 1.0f;
    double m_positionSec = 0.0;
    double m_durationSec = 0.0;
    float m_coverAspect = 1.0f;
    float m_seekGraceTimer = 0.0f;
    float m_volumeGraceTimer = 0.0f;
    std::string m_title;
    std::string m_artist;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_coverSrv;
};

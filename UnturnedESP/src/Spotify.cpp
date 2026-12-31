#include "Spotify.h"
#include "rdr/XorStr.h"

#include <audiopolicy.h>
#include <mmdeviceapi.h>
#include <wincodec.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Media.Control.h>
#include <winrt/Windows.Storage.Streams.h>

#include <algorithm>
#include <chrono>
#include <cwctype>

#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "windowsapp.lib")

using Microsoft::WRL::ComPtr;
using namespace winrt::Windows::Media::Control;
using namespace winrt::Windows::Storage::Streams;

namespace {

std::string WideToUtf8(std::wstring_view wide) {
    if (wide.empty()) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

bool IsProcessSpotify(DWORD pid) {
    if (pid == 0) return false;
    HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!proc) return false;
    wchar_t path[MAX_PATH]{};
    DWORD len = MAX_PATH;
    const BOOL ok = QueryFullProcessImageNameW(proc, 0, path, &len);
    CloseHandle(proc);
    if (!ok || len == 0) return false;
    std::wstring_view sv(path, len);
    const size_t slash = sv.find_last_of(L"\\/");
    if (slash != std::wstring_view::npos) sv = sv.substr(slash + 1);
    return _wcsicmp(std::wstring(sv).c_str(), RDR_CSTR(L"Spotify.exe")) == 0;
}

struct EnumCtx {
    HWND found = nullptr;
    std::wstring title;
};

BOOL CALLBACK EnumSpotifyWindows(HWND hwnd, LPARAM lParam) {
    if (!IsWindowVisible(hwnd)) return TRUE;
    const int len = GetWindowTextLengthW(hwnd);
    if (len <= 0) return TRUE;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (!IsProcessSpotify(pid)) return TRUE;

    std::wstring text(static_cast<size_t>(len) + 1, L'\0');
    const int copied = GetWindowTextW(hwnd, text.data(), len + 1);
    text.resize(copied > 0 ? static_cast<size_t>(copied) : 0);
    const std::wstring wGdi = RDR_STR(L"GDI+ Window");
    const std::wstring wIme = RDR_STR(L"Default IME");
    if (text.empty() || text == wGdi || text == wIme) return TRUE;

    auto* ctx = reinterpret_cast<EnumCtx*>(lParam);
    ctx->found = hwnd;
    ctx->title = std::move(text);
    return FALSE;
}

bool ContainsSpotify(std::wstring_view s) {
    const std::wstring needle = RDR_STR(L"spotify");
    for (size_t i = 0; i + needle.size() <= s.size(); ++i) {
        if (_wcsnicmp(s.data() + i, needle.c_str(), needle.size()) == 0) return true;
    }
    return false;
}

uint64_t HashBytes(const uint8_t* data, size_t size) {
    uint64_t h = 14695981039346656037ull;
    for (size_t i = 0; i < size; ++i) {
        h ^= data[i];
        h *= 1099511628211ull;
    }
    return h ? h : 1ull;
}

bool DecodeImageWIC(const uint8_t* data, size_t size, std::vector<uint8_t>& outRgba, uint32_t& outW, uint32_t& outH) {
    if (!data || size == 0) return false;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) return false;

    ComPtr<IWICStream> stream;
    if (FAILED(factory->CreateStream(&stream))) return false;
    if (FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data), static_cast<DWORD>(size)))) return false;

    ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnDemand, &decoder))) return false;

    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) return false;

    UINT w = 0, h = 0;
    if (FAILED(frame->GetSize(&w, &h)) || w == 0 || h == 0) return false;

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter))) return false;
    if (FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom))) {
        return false;
    }

    outRgba.resize(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
    if (FAILED(converter->CopyPixels(nullptr, w * 4u, static_cast<UINT>(outRgba.size()), outRgba.data()))) return false;

    auto isDark = [&](uint32_t x, uint32_t y) {
        const uint8_t* p = outRgba.data() + (static_cast<size_t>(y) * w + x) * 4u;
        return p[3] < 20 || (p[0] < 22 && p[1] < 22 && p[2] < 22);
    };

    uint32_t x0 = 0;
    uint32_t x1 = w;
    const uint32_t ySampleMax = std::max<uint32_t>(1, (h * 68u) / 100u);
    while (x0 < w / 3) {
        uint32_t nonDark = 0;
        for (uint32_t y = 0; y < ySampleMax; y += 2) {
            if (!isDark(x0, y)) ++nonDark;
        }
        if (nonDark * 6 >= ySampleMax) break;
        ++x0;
    }
    while (x1 > (w * 2) / 3) {
        uint32_t nonDark = 0;
        for (uint32_t y = 0; y < ySampleMax; y += 2) {
            if (!isDark(x1 - 1, y)) ++nonDark;
        }
        if (nonDark * 6 >= ySampleMax) break;
        --x1;
    }

    uint32_t y0 = 0;
    uint32_t y1 = h;
    const uint32_t artW = x1 - x0;
    if (artW >= 16) {

        const uint32_t checkY = (h * 88u) / 100u;
        if (isDark(x0 + 2, checkY) && isDark(x1 - 3, checkY)) {
            uint32_t scan = h;
            while (scan > (h * 50u) / 100u) {
                --scan;
                bool edgeDark = isDark(x0 + 2, scan) && isDark(x1 - 3, scan);
                if (!edgeDark) {
                    y1 = scan + 1;
                    break;
                }
            }
        }
        while (y0 < y1 / 4) {
            uint32_t nonDark = 0;
            for (uint32_t x = x0; x < x1; x += 2) {
                if (!isDark(x, y0)) ++nonDark;
            }
            if (nonDark * 6 >= artW) break;
            ++y0;
        }
    }

    if (x0 > 0 || y0 > 0 || x1 < w || y1 < h) {
        const uint32_t cw = x1 - x0;
        const uint32_t ch = y1 - y0;
        if (cw >= 16 && ch >= 16) {
            std::vector<uint8_t> cropped(static_cast<size_t>(cw) * static_cast<size_t>(ch) * 4u);
            for (uint32_t yy = 0; yy < ch; ++yy) {
                std::memcpy(cropped.data() + static_cast<size_t>(yy) * cw * 4u,
                            outRgba.data() + (static_cast<size_t>(y0 + yy) * w + x0) * 4u,
                            static_cast<size_t>(cw) * 4u);
            }
            outRgba = std::move(cropped);
            outW = cw;
            outH = ch;
            return true;
        }
    }

    outW = w;
    outH = h;
    return true;
}

void QuerySpotifyAudio(bool applyVolume, bool setMute, float newVol, bool newMute,
                       bool& outHasSession, float& ioVol, bool& ioMuted) {
    ComPtr<IMMDeviceEnumerator> enumerator;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioSessionManager2> mgr;
    ComPtr<IAudioSessionEnumerator> sessions;

    bool found = false;
    bool foundActive = false;
    bool anyMuted = false;
    if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&enumerator))) &&
        SUCCEEDED(enumerator->GetDefaultAudioEndpoint(eRender, eMultimedia, &device)) &&
        SUCCEEDED(device->Activate(__uuidof(IAudioSessionManager2), CLSCTX_ALL, nullptr,
                                   reinterpret_cast<void**>(mgr.GetAddressOf()))) &&
        SUCCEEDED(mgr->GetSessionEnumerator(&sessions))) {
        int count = 0;
        if (SUCCEEDED(sessions->GetCount(&count))) {
            for (int i = 0; i < count; ++i) {
                ComPtr<IAudioSessionControl> ctrl;
                if (FAILED(sessions->GetSession(i, &ctrl))) continue;
                ComPtr<IAudioSessionControl2> ctrl2;
                if (FAILED(ctrl.As(&ctrl2))) continue;
                DWORD pid = 0;
                if (FAILED(ctrl2->GetProcessId(&pid)) || !IsProcessSpotify(pid)) continue;
                ComPtr<ISimpleAudioVolume> vol;
                if (FAILED(ctrl.As(&vol))) continue;

                AudioSessionState state = AudioSessionStateInactive;
                ctrl->GetState(&state);
                const bool isActive = (state == AudioSessionStateActive);

                found = true;
                if (applyVolume) {
                    const float clamped = std::clamp(newVol, 0.0f, 1.0f);
                    vol->SetMasterVolume(clamped, nullptr);
                    ioVol = clamped;
                } else if (!foundActive || isActive) {
                    float v = 1.0f;
                    if (SUCCEEDED(vol->GetMasterVolume(&v))) ioVol = v;
                }
                if (setMute) {
                    vol->SetMute(newMute ? TRUE : FALSE, nullptr);
                    ioMuted = newMute;
                } else {
                    BOOL m = FALSE;
                    if (SUCCEEDED(vol->GetMute(&m)) && m != FALSE) anyMuted = true;
                }
                if (isActive) foundActive = true;
            }
        }
    }
    if (!setMute && found) ioMuted = anyMuted;
    outHasSession = found;
}

}

SpotifyController::SpotifyController() = default;

SpotifyController::~SpotifyController() {
    Stop();
}

void SpotifyController::Start() {
    if (m_worker.joinable()) return;
    m_stopFlag.store(false);
    m_worker = std::thread(&SpotifyController::WorkerLoop, this);
}

void SpotifyController::Stop() {
    m_stopFlag.store(true);
    if (m_worker.joinable()) m_worker.join();
}

void SpotifyController::WorkerLoop() {
    winrt::init_apartment(winrt::apartment_type::multi_threaded);

    std::string lastTrackKey;
    uint64_t lastThumbHash = 0;
    int thumbRetries = 0;
    int periodicCheck = 0;
    GlobalSystemMediaTransportControlsSessionManager manager{nullptr};

    while (!m_stopFlag.load()) {
        EnumCtx wctx;
        EnumWindows(EnumSpotifyWindows, reinterpret_cast<LPARAM>(&wctx));
        m_hwnd = wctx.found;

        bool running = (wctx.found != nullptr);
        bool playing = false;
        double posSec = 0.0;
        double durSec = 0.0;
        std::string title;
        std::string artist;
        std::vector<uint8_t> coverRgba;
        uint32_t coverW = 0, coverH = 0;
        bool coverUpdated = false;

        try {
            if (!manager) {
                manager = GlobalSystemMediaTransportControlsSessionManager::RequestAsync().get();
            }
            if (manager) {
                GlobalSystemMediaTransportControlsSession spotifySession{nullptr};
                const auto sessions = manager.GetSessions();
                for (uint32_t i = 0; i < sessions.Size(); ++i) {
                    const auto s = sessions.GetAt(i);
                    const winrt::hstring appId = s.SourceAppUserModelId();
                    if (ContainsSpotify(appId)) {
                        const auto pb = s.GetPlaybackInfo();
                        const bool isPlaying = (pb.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);
                        if (!spotifySession || isPlaying) {
                            spotifySession = s;
                            if (isPlaying) break;
                        }
                    }
                }
                if (spotifySession) {
                    running = true;
                    const auto pb = spotifySession.GetPlaybackInfo();
                    playing = (pb.PlaybackStatus() == GlobalSystemMediaTransportControlsSessionPlaybackStatus::Playing);

                    const auto tl = spotifySession.GetTimelineProperties();
                    const int64_t startTicks = tl.StartTime().count();
                    const double startS = static_cast<double>(startTicks) / 10000000.0;
                    const double endS = static_cast<double>(tl.EndTime().count()) / 10000000.0;
                    const double curS = static_cast<double>(tl.Position().count()) / 10000000.0;
                    durSec = std::max(0.0, endS - startS);
                    posSec = std::clamp(curS - startS, 0.0, durSec > 0.0 ? durSec : 1e9);

                    const double seekReq = m_pendingSeekSec.exchange(-1.0);
                    if (seekReq >= 0.0 && durSec > 0.0) {
                        const double clamped = std::clamp(seekReq, 0.0, durSec);
                        const int64_t targetTicks = startTicks + static_cast<int64_t>(clamped * 10000000.0);
                        spotifySession.TryChangePlaybackPositionAsync(targetTicks).get();
                        posSec = clamped;
                    }

                    const auto props = spotifySession.TryGetMediaPropertiesAsync().get();
                    if (props) {
                        title = WideToUtf8(props.Title());
                        artist = WideToUtf8(props.Artist());
                        const std::string key = title + "|" + artist;
                        if (m_forceRefresh.exchange(false)) {
                            thumbRetries = 12;
                        }
                        if (!key.empty() && key != "|" && key != lastTrackKey) {
                            lastTrackKey = key;
                            thumbRetries = 12;
                        }
                        if (++periodicCheck >= 4) {
                            periodicCheck = 0;
                            if (thumbRetries == 0) thumbRetries = 1;
                        }
                        if (thumbRetries > 0) {
                            --thumbRetries;
                            const auto thumb = props.Thumbnail();
                            if (thumb) {
                                const auto stream = thumb.OpenReadAsync().get();
                                if (stream && stream.Size() > 0 && stream.Size() < 8 * 1024 * 1024) {
                                    const uint32_t sz = static_cast<uint32_t>(stream.Size());
                                    Buffer buf(sz);
                                    stream.ReadAsync(buf, sz, InputStreamOptions::None).get();
                                    DataReader reader = DataReader::FromBuffer(buf);
                                    std::vector<uint8_t> raw(buf.Length());
                                    if (!raw.empty()) {
                                        reader.ReadBytes(raw);
                                        const uint64_t h = HashBytes(raw.data(), raw.size());
                                        if (h != lastThumbHash) {
                                            if (DecodeImageWIC(raw.data(), raw.size(), coverRgba, coverW, coverH)) {
                                                lastThumbHash = h;
                                                coverUpdated = true;
                                            }
                                        }
                                    }
                                }
                            } else if (lastThumbHash != 0) {
                                lastThumbHash = 0;
                                coverUpdated = true;
                            }
                        }
                    }
                }
            }
        } catch (...) {
            manager = nullptr;
        }

        const std::wstring s1 = RDR_STR(L"Spotify");
        const std::wstring s2 = RDR_STR(L"Spotify Free");
        const std::wstring s3 = RDR_STR(L"Spotify Premium");
        if (title.empty() && wctx.found && wctx.title != s1 && wctx.title != s2 && wctx.title != s3) {
            playing = true;
            const size_t sep = wctx.title.find(L" - ");
            if (sep != std::wstring::npos) {
                artist = WideToUtf8(std::wstring_view(wctx.title).substr(0, sep));
                title = WideToUtf8(std::wstring_view(wctx.title).substr(sep + 3));
            } else {
                title = WideToUtf8(wctx.title);
            }
        }

        bool hasSession = false;
        float vol = 1.0f;
        bool muted = false;
        QuerySpotifyAudio(false, false, 0.0f, false, hasSession, vol, muted);

        {
            std::lock_guard<std::mutex> lock(m_shared.mutex);
            m_shared.running = running;
            m_shared.playing = playing;
            m_shared.hasSession = hasSession;
            m_shared.volume = vol;
            m_shared.muted = muted;
            m_shared.positionSec = posSec;
            m_shared.durationSec = durSec;
            if (!title.empty()) m_shared.title = std::move(title);
            if (!artist.empty() || !m_shared.title.empty()) m_shared.artist = std::move(artist);
            if (coverUpdated) {
                m_shared.coverRgba = std::move(coverRgba);
                m_shared.coverW = coverW;
                m_shared.coverH = coverH;
                m_shared.coverDirty = true;
            }
        }

        for (int s = 0; s < 7 && !m_stopFlag.load(); ++s) {
            if (m_pendingSeekSec.load() >= 0.0 || m_forceRefresh.load()) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    }

    winrt::uninit_apartment();
}

void SpotifyController::Update(float dt) {
    if (m_seekGraceTimer > 0.0f) m_seekGraceTimer = std::max(0.0f, m_seekGraceTimer - dt);
    if (m_volumeGraceTimer > 0.0f) m_volumeGraceTimer = std::max(0.0f, m_volumeGraceTimer - dt);

    bool wasPlaying = m_playing;
    {
        std::lock_guard<std::mutex> lock(m_shared.mutex);
        m_running = m_shared.running;
        m_playing = m_shared.playing;
        m_hasSession = m_shared.hasSession;
        if (m_volumeGraceTimer <= 0.0f) {
            m_muted = m_shared.muted;
            m_volume = m_shared.volume;
        }
        m_durationSec = m_shared.durationSec;
        if (!m_shared.title.empty()) m_title = m_shared.title;
        m_artist = m_shared.artist;

        if (m_seekGraceTimer <= 0.0f &&
            (std::abs(m_shared.positionSec - m_positionSec) > 1.2 || !m_playing || !wasPlaying)) {
            m_positionSec = m_shared.positionSec;
        }
    }
    if (m_playing && m_durationSec > 0.0) {
        m_positionSec = std::min(m_durationSec, m_positionSec + static_cast<double>(dt));
    }
}

ID3D11ShaderResourceView* SpotifyController::CoverSRV(ID3D11Device* device) {
    std::vector<uint8_t> rgba;
    uint32_t w = 0, h = 0;
    bool dirty = false;
    {
        std::lock_guard<std::mutex> lock(m_shared.mutex);
        if (m_shared.coverDirty) {
            dirty = true;
            m_shared.coverDirty = false;
            rgba = m_shared.coverRgba;
            w = m_shared.coverW;
            h = m_shared.coverH;
        }
    }
    if (dirty) {
        m_coverSrv.Reset();
        if (device && w > 0 && h > 0 && rgba.size() == static_cast<size_t>(w) * h * 4u) {
            D3D11_TEXTURE2D_DESC td{};
            td.Width = w;
            td.Height = h;
            td.MipLevels = 1;
            td.ArraySize = 1;
            td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            td.SampleDesc.Count = 1;
            td.Usage = D3D11_USAGE_IMMUTABLE;
            td.BindFlags = D3D11_BIND_SHADER_RESOURCE;

            D3D11_SUBRESOURCE_DATA sd{};
            sd.pSysMem = rgba.data();
            sd.SysMemPitch = w * 4u;

            ComPtr<ID3D11Texture2D> tex;
            if (SUCCEEDED(device->CreateTexture2D(&td, &sd, &tex))) {
                D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
                srvDesc.Format = td.Format;
                srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                srvDesc.Texture2D.MipLevels = 1;
                if (SUCCEEDED(device->CreateShaderResourceView(tex.Get(), &srvDesc, &m_coverSrv))) {
                    m_coverAspect = static_cast<float>(w) / static_cast<float>(h);
                }
            }
        }
    }
    return m_coverSrv.Get();
}

void SpotifyController::SendMediaCommand(UINT appCommand, WORD fallbackVk) {
    if (m_hwnd && IsWindow(m_hwnd)) {
        PostMessageW(m_hwnd, WM_APPCOMMAND, 0, MAKELPARAM(0, appCommand));
        return;
    }
    INPUT inputs[2]{};
    inputs[0].type = INPUT_KEYBOARD;
    inputs[0].ki.wVk = fallbackVk;
    inputs[1].type = INPUT_KEYBOARD;
    inputs[1].ki.wVk = fallbackVk;
    inputs[1].ki.dwFlags = KEYEVENTF_KEYUP;
    SendInput(2, inputs, sizeof(INPUT));
}

void SpotifyController::PlayPause() {
    SendMediaCommand(APPCOMMAND_MEDIA_PLAY_PAUSE, VK_MEDIA_PLAY_PAUSE);
}

void SpotifyController::Next() {
    m_forceRefresh.store(true);
    SendMediaCommand(APPCOMMAND_MEDIA_NEXTTRACK, VK_MEDIA_NEXT_TRACK);
}

void SpotifyController::Previous() {
    m_forceRefresh.store(true);
    SendMediaCommand(APPCOMMAND_MEDIA_PREVIOUSTRACK, VK_MEDIA_PREV_TRACK);
}

void SpotifyController::SeekSeconds(double seconds) {
    if (m_durationSec <= 0.0) return;
    const double clamped = std::clamp(seconds, 0.0, m_durationSec);
    m_positionSec = clamped;
    m_seekGraceTimer = 1.5f;
    m_pendingSeekSec.store(clamped);
}

void SpotifyController::SetVolume(float volume01) {
    m_volume = std::clamp(volume01, 0.0f, 1.0f);
    m_muted = false;
    m_volumeGraceTimer = 0.8f;
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = (hr == S_OK || hr == S_FALSE);
    bool has = false;
    QuerySpotifyAudio(true, true, m_volume, false, has, m_volume, m_muted);
    if (didInit) CoUninitialize();
}

void SpotifyController::ToggleMute() {
    m_muted = !m_muted;
    m_volumeGraceTimer = 0.8f;
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const bool didInit = (hr == S_OK || hr == S_FALSE);
    bool has = false;
    float vol = m_volume;
    QuerySpotifyAudio(false, true, 0.0f, m_muted, has, vol, m_muted);
    if (didInit) CoUninitialize();
}

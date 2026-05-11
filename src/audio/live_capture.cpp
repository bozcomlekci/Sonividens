// src/audio/live_capture.cpp
#include "audio/live_capture.hpp"

#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>

#include <chrono>
#include <iostream>
#include <thread>

namespace sonividens::audio {

namespace {

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0,
                                      w.data(), static_cast<int>(w.size()),
                                      nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0,
                        w.data(), static_cast<int>(w.size()),
                        out.data(), n, nullptr, nullptr);
    return out;
}

bool is_float_format(const WAVEFORMATEX* wf) {
    if (!wf) return false;
    if (wf->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) return true;
    if (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(wf);
        return IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
    }
    return false;
}

} // namespace

LiveCapture::LiveCapture()  = default;
LiveCapture::~LiveCapture() { stop(); }

std::vector<AudioDeviceInfo> LiveCapture::enumerate_render_devices() {
    std::vector<AudioDeviceInfo> out;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool initialized_com = (hr == S_OK || hr == S_FALSE);

    IMMDeviceEnumerator* enumerator = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&enumerator)))) {
        if (initialized_com) CoUninitialize();
        return out;
    }

    IMMDevice* default_device = nullptr;
    enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &default_device);
    LPWSTR default_id = nullptr;
    if (default_device) default_device->GetId(&default_id);

    IMMDeviceCollection* coll = nullptr;
    enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &coll);
    UINT count = 0;
    if (coll) coll->GetCount(&count);

    for (UINT i = 0; i < count; ++i) {
        IMMDevice* dev = nullptr;
        if (FAILED(coll->Item(i, &dev))) continue;
        LPWSTR id = nullptr;
        dev->GetId(&id);

        IPropertyStore* props = nullptr;
        dev->OpenPropertyStore(STGM_READ, &props);
        PROPVARIANT name; PropVariantInit(&name);
        std::wstring friendly;
        if (props && SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &name))
            && name.vt == VT_LPWSTR && name.pwszVal) {
            friendly = name.pwszVal;
        }
        PropVariantClear(&name);
        if (props) props->Release();

        AudioDeviceInfo info;
        info.id            = id ? id : L"";
        info.friendly_name = narrow(friendly);
        info.is_default    = (default_id && id && std::wstring(default_id) == id);
        out.push_back(std::move(info));

        if (id) CoTaskMemFree(id);
        dev->Release();
    }

    if (default_id) CoTaskMemFree(default_id);
    if (default_device) default_device->Release();
    if (coll) coll->Release();
    enumerator->Release();
    if (initialized_com) CoUninitialize();
    return out;
}

bool LiveCapture::start(const std::wstring& device_id) {
    if (running_.load()) return true;
    running_.store(true);
    thread_ = std::thread(&LiveCapture::capture_loop_, this, device_id);
    return true; // active_ flips true once the thread successfully opens the device
}

void LiveCapture::stop() {
    running_.store(false);
    if (thread_.joinable()) thread_.join();
    active_.store(false);
}

FeatureFrame LiveCapture::latest() const {
    if (!analyzer_) return {};
    return analyzer_->latest();
}

void LiveCapture::capture_loop_(std::wstring device_id) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool initialized_com = (hr == S_OK || hr == S_FALSE);

    IMMDeviceEnumerator* enumerator = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&enumerator)))) {
        if (initialized_com) CoUninitialize();
        return;
    }

    IMMDevice* device = nullptr;
    if (device_id.empty()) {
        enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    } else {
        enumerator->GetDevice(device_id.c_str(), &device);
    }
    if (!device) {
        enumerator->Release();
        if (initialized_com) CoUninitialize();
        return;
    }

    IAudioClient* audio_client = nullptr;
    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(&audio_client)))) {
        device->Release(); enumerator->Release();
        if (initialized_com) CoUninitialize();
        return;
    }

    WAVEFORMATEX* mix = nullptr;
    audio_client->GetMixFormat(&mix);
    const std::uint32_t sr = mix ? mix->nSamplesPerSec : 48000;
    const std::uint16_t ch = mix ? mix->nChannels       : 2;
    const bool is_float    = is_float_format(mix);
    const std::uint16_t bytes_per_sample =
        mix ? static_cast<std::uint16_t>(mix->wBitsPerSample / 8) : 4;

    constexpr REFERENCE_TIME hns_buffer = 200 * 10000; // 200 ms
    if (FAILED(audio_client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                        AUDCLNT_STREAMFLAGS_LOOPBACK,
                                        hns_buffer, 0, mix, nullptr))) {
        if (mix) CoTaskMemFree(mix);
        audio_client->Release(); device->Release(); enumerator->Release();
        if (initialized_com) CoUninitialize();
        return;
    }

    IAudioCaptureClient* capture_client = nullptr;
    audio_client->GetService(__uuidof(IAudioCaptureClient),
                             reinterpret_cast<void**>(&capture_client));

    analyzer_ = std::make_unique<LiveAnalyzer>(sr);

    if (FAILED(audio_client->Start())) {
        capture_client->Release(); audio_client->Release();
        device->Release(); enumerator->Release();
        if (mix) CoTaskMemFree(mix);
        if (initialized_com) CoUninitialize();
        return;
    }

    active_.store(true);

    while (running_.load()) {
        UINT32 packet_size = 0;
        if (FAILED(capture_client->GetNextPacketSize(&packet_size))) break;

        while (packet_size != 0 && running_.load()) {
            BYTE*  data         = nullptr;
            UINT32 frames_avail = 0;
            DWORD  flags        = 0;
            HRESULT ghr = capture_client->GetBuffer(&data, &frames_avail,
                                                    &flags, nullptr, nullptr);
            if (ghr == AUDCLNT_E_DEVICE_INVALIDATED) { running_.store(false); break; }
            if (FAILED(ghr)) break;

            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;

            for (UINT32 f = 0; f < frames_avail; ++f) {
                float mono = 0.0f;
                if (!silent) {
                    if (is_float) {
                        const float* p =
                            reinterpret_cast<const float*>(data + f * bytes_per_sample * ch);
                        for (std::uint16_t c = 0; c < ch; ++c) mono += p[c];
                    } else if (bytes_per_sample == 2) {
                        const std::int16_t* p =
                            reinterpret_cast<const std::int16_t*>(data + f * 2 * ch);
                        for (std::uint16_t c = 0; c < ch; ++c)
                            mono += static_cast<float>(p[c]) / 32768.0f;
                    }
                    if (ch > 0) mono /= static_cast<float>(ch);
                }
                analyzer_->push_sample(mono);
            }

            capture_client->ReleaseBuffer(frames_avail);
            if (FAILED(capture_client->GetNextPacketSize(&packet_size))) {
                running_.store(false);
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    audio_client->Stop();
    capture_client->Release();
    audio_client->Release();
    device->Release();
    enumerator->Release();
    if (mix) CoTaskMemFree(mix);
    if (initialized_com) CoUninitialize();

    active_.store(false);
}

} // namespace sonividens::audio

// src/audio/live_capture.hpp
#pragma once

#include "audio/features.hpp"
#include "audio/live_analyzer.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace sonividens::audio {

struct AudioDeviceInfo {
    std::wstring id;
    std::string  friendly_name;
    bool         is_default = false;
};

class LiveCapture {
public:
    LiveCapture();
    ~LiveCapture();
    LiveCapture(const LiveCapture&) = delete;
    LiveCapture& operator=(const LiveCapture&) = delete;

    static std::vector<AudioDeviceInfo> enumerate_render_devices();

    // device_id == L"" -> use default eConsole render endpoint.
    bool start(const std::wstring& device_id = L"");
    void stop();
    [[nodiscard]] FeatureFrame latest() const;
    [[nodiscard]] bool         is_active() const { return active_.load(); }

private:
    void capture_loop_(std::wstring device_id);

    std::unique_ptr<LiveAnalyzer> analyzer_;
    std::thread       thread_;
    std::atomic<bool> running_ {false};
    std::atomic<bool> active_  {false};
};

} // namespace sonividens::audio

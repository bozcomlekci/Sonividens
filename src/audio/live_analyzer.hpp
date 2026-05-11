// src/audio/live_analyzer.hpp
#pragma once

#include "audio/features.hpp"
#include "audio/fft.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace sonividens::audio {

class LiveAnalyzer {
public:
    LiveAnalyzer(std::uint32_t sample_rate,
                 std::size_t   window_size = 1024,
                 std::size_t   hop_size    = 256);
    bool push_sample(float mono_sample);
    [[nodiscard]] FeatureFrame latest() const;
private:
    void analyze_();
    std::uint32_t        sample_rate_;
    std::size_t          window_size_, hop_size_;
    std::vector<float>   buffer_;
    std::size_t          write_idx_ = 0;
    std::size_t          since_last_hop_ = 0;
    std::vector<float>   hann_window_;
    std::vector<float>   magnitudes_, prev_magnitudes_;
    FFT                  fft_;
    mutable std::mutex   frame_mutex_;
    FeatureFrame         latest_frame_ {};
    float sub_bass_smooth_ = 0, bass_smooth_ = 0, low_mid_smooth_ = 0;
    float mid_smooth_      = 0, presence_smooth_ = 0, high_smooth_ = 0;
    float onset_smooth_    = 0, beat_smooth_     = 0;
    std::array<float, kSpectrumBarCount> spectrum_smooth_ {};
};

} // namespace sonividens::audio

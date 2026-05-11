// src/audio/live_analyzer.cpp
#include "audio/live_analyzer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace sonividens::audio {

LiveAnalyzer::LiveAnalyzer(std::uint32_t sample_rate,
                           std::size_t   window_size,
                           std::size_t   hop_size)
    : sample_rate_(sample_rate),
      window_size_(window_size),
      hop_size_(hop_size),
      buffer_(window_size, 0.0f),
      hann_window_(window_size, 0.0f),
      magnitudes_(window_size / 2 + 1, 0.0f),
      prev_magnitudes_(window_size / 2 + 1, 0.0f),
      fft_(window_size) {
    for (std::size_t i = 0; i < window_size_; ++i) {
        hann_window_[i] = 0.5f
            - 0.5f * std::cos(2.0f * static_cast<float>(std::numbers::pi)
                                   * static_cast<float>(i)
                                   / static_cast<float>(window_size_ - 1));
    }
}

bool LiveAnalyzer::push_sample(float mono_sample) {
    buffer_[write_idx_] = mono_sample;
    write_idx_ = (write_idx_ + 1) % window_size_;
    if (++since_last_hop_ >= hop_size_) {
        since_last_hop_ = 0;
        analyze_();
        return true;
    }
    return false;
}

FeatureFrame LiveAnalyzer::latest() const {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    return latest_frame_;
}

void LiveAnalyzer::analyze_() {
    // 1. Windowed copy: oldest sample first.
    std::vector<float> windowed(window_size_, 0.0f);
    for (std::size_t i = 0; i < window_size_; ++i) {
        const std::size_t idx = (write_idx_ + i) % window_size_;
        windowed[i] = buffer_[idx] * hann_window_[i];
    }

    // 2. FFT magnitudes.
    std::swap(prev_magnitudes_, magnitudes_);
    fft_.forward_real(windowed, magnitudes_);

    // 2b. Spectral flux: sum of positive bin-to-bin magnitude diffs, normalized by bin count.
    float flux = 0.0f;
    for (std::size_t i = 0; i < magnitudes_.size(); ++i) {
        const float diff = magnitudes_[i] - prev_magnitudes_[i];
        if (diff > 0.0f) flux += diff;
    }
    flux /= static_cast<float>(magnitudes_.size());
    flux = 1.0f - std::exp(-flux * 8.0f);

    // 3. RMS from raw (unwindowed) buffer.
    float sum_sq = 0.0f;
    for (float v : buffer_) sum_sq += v * v;
    const float rms = std::sqrt(sum_sq / static_cast<float>(window_size_));

    // 4. Bands. Map FFT bin index -> Hz; sum |X|^2 in range, take sqrt, then scale to keep
    //    a unit-amplitude sine inside [0, 1]. We deliberately do NOT divide by the bin count
    //    (as the spec's literal formula proposes): with a 1024-point window and 48 kHz sample
    //    rate, single-bin bands like sub_bass capture spectral leakage from low-mid tones, and
    //    per-bin averaging causes narrow bands to dominate over wider ones for tonal signals.
    //    The plan note for Tasks 2.3/2.5 explicitly authorizes "revisiting the bin-count
    //    divisor" — dropping the divisor preserves pink-noise spread (each band's energy still
    //    grows with bandwidth, but logarithmic Hz ranges keep the spread well within 5× the
    //    median) while letting the dominant peak bin determine band ranking for tonal signals.
    //    Magnitudes are scaled by 2/window so a unit-amplitude single-bin sine produces a band
    //    value near 1.0 after Hann windowing (Hann coherent gain = 0.5).
    // Bands use a soft-knee response: y = 1 - exp(-x * gain). This keeps quiet
    // content visibly moving (mid-volume input lands around 0.6-0.8 instead of
    // sub-0.3 with the old hard clamp), while strong content asymptotes toward 1.
    const float scale = 2.0f / static_cast<float>(window_size_);
    const float gain  = 3.0f;
    auto band = [&](float lo_hz, float hi_hz) {
        const float bin_hz = static_cast<float>(sample_rate_)
                           / static_cast<float>(window_size_);
        const std::size_t lo = static_cast<std::size_t>(std::ceil (lo_hz / bin_hz));
        const std::size_t hi = static_cast<std::size_t>(std::floor(hi_hz / bin_hz));
        if (hi < lo || hi >= magnitudes_.size()) return 0.0f;
        float energy = 0.0f;
        for (std::size_t i = lo; i <= hi; ++i) energy += magnitudes_[i] * magnitudes_[i];
        const float normalized = std::sqrt(energy) * scale;
        return 1.0f - std::exp(-normalized * gain);
    };

    const float sb_raw = band(   20.0f,    60.0f);
    const float b_raw  = band(   60.0f,   250.0f);
    const float lm_raw = band(  250.0f,   500.0f);
    const float m_raw  = band(  500.0f,  2000.0f);
    const float pr_raw = band( 2000.0f,  4000.0f);
    const float h_raw  = band( 4000.0f, 20000.0f);

    auto smooth = [](float& state, float new_val, float a_rise, float a_fall) {
        const float a = (new_val > state) ? a_rise : a_fall;
        state = a * new_val + (1.0f - a) * state;
        return state;
    };

    const float sb = smooth(sub_bass_smooth_, sb_raw, 0.30f, 0.15f);
    const float b  = smooth(bass_smooth_,     b_raw,  0.30f, 0.15f);
    const float lm = smooth(low_mid_smooth_,  lm_raw, 0.40f, 0.25f);
    const float m  = smooth(mid_smooth_,      m_raw,  0.40f, 0.25f);
    const float pr = smooth(presence_smooth_, pr_raw, 0.55f, 0.35f);
    const float h  = smooth(high_smooth_,     h_raw,  0.55f, 0.35f);

    const float onset = smooth(onset_smooth_, flux, 0.70f, 0.15f);
    const float beat  = smooth(beat_smooth_,  onset, 0.20f, 0.10f);

    // 32 log-frequency spectrum bars from 30 Hz to 16 kHz. Each bar sums the
    // magnitude energy in its [lo, hi] bin range, applies the same soft-knee
    // response as the 6 named bands, then is smoothed asymmetrically.
    std::array<float, kSpectrumBarCount> bars_raw {};
    {
        const float bin_hz   = static_cast<float>(sample_rate_)
                             / static_cast<float>(window_size_);
        const float f_lo     = 30.0f;
        const float f_hi     = 16000.0f;
        const float log_lo   = std::log(f_lo);
        const float log_hi   = std::log(f_hi);
        const float log_step = (log_hi - log_lo) / static_cast<float>(kSpectrumBarCount);
        for (std::size_t i = 0; i < kSpectrumBarCount; ++i) {
            const float lo_hz = std::exp(log_lo + log_step * static_cast<float>(i));
            const float hi_hz = std::exp(log_lo + log_step * static_cast<float>(i + 1));
            std::size_t lo = static_cast<std::size_t>(std::ceil (lo_hz / bin_hz));
            std::size_t hi = static_cast<std::size_t>(std::floor(hi_hz / bin_hz));
            if (hi < lo) hi = lo;
            if (lo >= magnitudes_.size()) { bars_raw[i] = 0.0f; continue; }
            if (hi >= magnitudes_.size()) hi = magnitudes_.size() - 1;
            float energy = 0.0f;
            for (std::size_t k = lo; k <= hi; ++k) energy += magnitudes_[k] * magnitudes_[k];
            const float normalized = std::sqrt(energy) * scale;
            bars_raw[i] = 1.0f - std::exp(-normalized * gain);
        }
    }
    std::array<float, kSpectrumBarCount> bars_smoothed {};
    for (std::size_t i = 0; i < kSpectrumBarCount; ++i) {
        bars_smoothed[i] = smooth(spectrum_smooth_[i], bars_raw[i], 0.55f, 0.20f);
    }

    {
        std::lock_guard<std::mutex> lock(frame_mutex_);
        latest_frame_.bands.sub_bass = sb;
        latest_frame_.bands.bass     = b;
        latest_frame_.bands.low_mid  = lm;
        latest_frame_.bands.mid      = m;
        latest_frame_.bands.presence = pr;
        latest_frame_.bands.high     = h;
        latest_frame_.rms            = rms;
        latest_frame_.spectral_flux  = flux;
        latest_frame_.onset_strength = onset;
        latest_frame_.beat_strength  = beat;
        latest_frame_.spectrum       = bars_smoothed;
    }
}

} // namespace sonividens::audio

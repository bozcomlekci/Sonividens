#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace sonividens::audio {

enum class SectionType : std::uint8_t {
    Intro,
    Verse,
    Chorus,
    Breakdown,
    Bridge,
    Outro,
    Unknown
};

struct SpectrumBands {
    float sub_bass = 0.0f;
    float bass = 0.0f;
    float low_mid = 0.0f;
    float mid = 0.0f;
    float presence = 0.0f;
    float high = 0.0f;

    [[nodiscard]] std::array<float, 6> as_array() const {
        return {sub_bass, bass, low_mid, mid, presence, high};
    }
};

// 32 log-frequency spectrum bars (~30 Hz to ~16 kHz). Populated by LiveAnalyzer;
// zeroed for offline FeatureBank playback.
inline constexpr std::size_t kSpectrumBarCount = 32;

struct FeatureFrame {
    double time_seconds = 0.0;
    float rms = 0.0f;
    float beat_strength = 0.0f;
    float onset_strength = 0.0f;
    float spectral_flux = 0.0f;
    SpectrumBands bands {};
    std::array<float, kSpectrumBarCount> spectrum {};
};

struct BeatMarker {
    double time_seconds = 0.0;
    std::uint32_t beat_index = 0;
    std::uint32_t bar_index = 0;
    float confidence = 1.0f;
};

struct SectionMarker {
    double begin_seconds = 0.0;
    double end_seconds = 0.0;
    SectionType type = SectionType::Unknown;
    std::string label;
};

struct AudioFeatures {
    double bpm = 120.0;
    std::uint32_t beats_per_bar = 4;
    std::vector<BeatMarker> beats;
    std::vector<SectionMarker> sections;
    std::vector<FeatureFrame> frames;

    [[nodiscard]] bool empty() const {
        return beats.empty() && frames.empty();
    }
};

[[nodiscard]] std::optional<SectionType> parse_section_type(const std::string& token);
[[nodiscard]] const char* to_string(SectionType type);

} // namespace sonividens::audio

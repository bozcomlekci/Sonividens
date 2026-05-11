#include "audio/feature_bank.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace sonividens::audio {
namespace {

float lerp(float a, float b, double t) {
    return static_cast<float>(a + (b - a) * t);
}

SpectrumBands lerp_bands(const SpectrumBands& a, const SpectrumBands& b, double t) {
    return SpectrumBands {
        .sub_bass = lerp(a.sub_bass, b.sub_bass, t),
        .bass     = lerp(a.bass,     b.bass,     t),
        .low_mid  = lerp(a.low_mid,  b.low_mid,  t),
        .mid      = lerp(a.mid,      b.mid,      t),
        .presence = lerp(a.presence, b.presence, t),
        .high     = lerp(a.high,     b.high,     t),
    };
}

}

bool FeatureBank::load_from_file(const std::string& path, std::string* error_message) {
    std::ifstream input(path);
    if (!input) {
        if (error_message) {
            *error_message = "unable to open feature file: " + path;
        }
        return false;
    }

    AudioFeatures loaded {};
    std::string line;
    std::size_t line_number = 0;
    while (std::getline(input, line)) {
        ++line_number;
        if (line.empty() || line[0] == '#') {
            continue;
        }

        std::istringstream stream(line);
        std::string tag;
        stream >> tag;

        if (tag == "bpm") {
            stream >> loaded.bpm;
        } else if (tag == "beats_per_bar") {
            stream >> loaded.beats_per_bar;
        } else if (tag == "beat") {
            BeatMarker beat {};
            stream >> beat.time_seconds >> beat.beat_index >> beat.bar_index >> beat.confidence;
            loaded.beats.push_back(beat);
        } else if (tag == "section") {
            SectionMarker section {};
            std::string type_token;
            stream >> section.begin_seconds >> section.end_seconds >> type_token >> section.label;
            const auto parsed = parse_section_type(type_token);
            if (!parsed) {
                if (error_message) {
                    *error_message = "invalid section type on line " + std::to_string(line_number);
                }
                return false;
            }
            section.type = *parsed;
            loaded.sections.push_back(section);
        } else if (tag == "frame") {
            FeatureFrame frame {};
            stream >> frame.time_seconds
                   >> frame.rms
                   >> frame.beat_strength
                   >> frame.onset_strength
                   >> frame.spectral_flux
                   >> frame.bands.sub_bass
                   >> frame.bands.bass
                   >> frame.bands.low_mid
                   >> frame.bands.mid
                   >> frame.bands.presence
                   >> frame.bands.high;
            loaded.frames.push_back(frame);
        } else {
            if (error_message) {
                *error_message = "unknown tag on line " + std::to_string(line_number) + ": " + tag;
            }
            return false;
        }
    }

    std::sort(loaded.frames.begin(), loaded.frames.end(), [](const FeatureFrame& a, const FeatureFrame& b) {
        return a.time_seconds < b.time_seconds;
    });
    std::sort(loaded.sections.begin(), loaded.sections.end(), [](const SectionMarker& a, const SectionMarker& b) {
        return a.begin_seconds < b.begin_seconds;
    });
    std::sort(loaded.beats.begin(), loaded.beats.end(), [](const BeatMarker& a, const BeatMarker& b) {
        return a.time_seconds < b.time_seconds;
    });

    features_ = std::move(loaded);
    return true;
}

const AudioFeatures& FeatureBank::features() const {
    return features_;
}

FeatureFrame FeatureBank::sample(double time_seconds) const {
    if (features_.frames.empty()) {
        return {};
    }
    if (time_seconds <= features_.frames.front().time_seconds) {
        return features_.frames.front();
    }
    if (time_seconds >= features_.frames.back().time_seconds) {
        return features_.frames.back();
    }

    const auto upper = std::lower_bound(features_.frames.begin(), features_.frames.end(), time_seconds,
        [](const FeatureFrame& frame, double value) {
            return frame.time_seconds < value;
        });
    const auto lower = upper - 1;
    const double span = upper->time_seconds - lower->time_seconds;
    const double t = span <= 0.0 ? 0.0 : (time_seconds - lower->time_seconds) / span;

    FeatureFrame result {};
    result.time_seconds    = time_seconds;
    result.rms             = lerp(lower->rms,            upper->rms,            t);
    result.beat_strength   = lerp(lower->beat_strength,  upper->beat_strength,  t);
    result.onset_strength  = lerp(lower->onset_strength, upper->onset_strength, t);
    result.spectral_flux   = lerp(lower->spectral_flux,  upper->spectral_flux,  t);
    result.bands           = lerp_bands(lower->bands, upper->bands, t);
    return result;
}

const SectionMarker* FeatureBank::section_at(double time_seconds) const {
    for (const auto& section : features_.sections) {
        if (time_seconds >= section.begin_seconds && time_seconds < section.end_seconds) {
            return &section;
        }
    }
    return nullptr;
}

} // namespace sonividens::audio

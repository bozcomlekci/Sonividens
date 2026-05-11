#pragma once

#include "audio/features.hpp"

#include <optional>
#include <string>

namespace sonividens::audio {

class FeatureBank {
public:
    [[nodiscard]] bool load_from_file(const std::string& path, std::string* error_message = nullptr);
    [[nodiscard]] const AudioFeatures& features() const;
    [[nodiscard]] FeatureFrame sample(double time_seconds) const;
    [[nodiscard]] const SectionMarker* section_at(double time_seconds) const;

private:
    AudioFeatures features_ {};
};

} // namespace sonividens::audio

#include "audio/features.hpp"

#include <algorithm>
#include <cctype>

namespace sonividens::audio {

std::optional<SectionType> parse_section_type(const std::string& token) {
    std::string lowered = token;
    std::transform(lowered.begin(), lowered.end(), lowered.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });

    if (lowered == "intro") return SectionType::Intro;
    if (lowered == "verse") return SectionType::Verse;
    if (lowered == "chorus") return SectionType::Chorus;
    if (lowered == "breakdown") return SectionType::Breakdown;
    if (lowered == "bridge") return SectionType::Bridge;
    if (lowered == "outro") return SectionType::Outro;
    if (lowered == "unknown") return SectionType::Unknown;
    return std::nullopt;
}

const char* to_string(SectionType type) {
    switch (type) {
        case SectionType::Intro: return "intro";
        case SectionType::Verse: return "verse";
        case SectionType::Chorus: return "chorus";
        case SectionType::Breakdown: return "breakdown";
        case SectionType::Bridge: return "bridge";
        case SectionType::Outro: return "outro";
        case SectionType::Unknown: return "unknown";
    }
    return "unknown";
}

} // namespace sonividens::audio

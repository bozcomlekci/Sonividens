#pragma once

// Live controls for the geometry visuals (the strange attractors). App sets
// them from the keyboard and passes them down in VisualUniforms; every
// attractor shares them. Plain data and arithmetic, so it builds and tests
// on any platform.

#include <algorithm>
#include <cmath>

namespace sonividens::render {

struct GeometryControls {
    static constexpr int kDefaultLeads = 5;   // as in the Music of Mathematics animation
    static constexpr int kMinLeads     = 1;
    static constexpr int kMaxLeads     = 12;  // == AttractorSystem::kMaxLeads

    // Trail length and flow speed move in steps of sqrt(2): trails from
    // 0.25x to 2x each visual's default length, speed from 0.25x to 4x.
    static constexpr int kMinTrailStep = -4;
    static constexpr int kMaxTrailStep = 2;
    static constexpr int kMinSpeedStep = -4;
    static constexpr int kMaxSpeedStep = 4;

    static constexpr int kPaletteCount = 6;   // see kControlPalettes; 0 = native

    int  leads       = kDefaultLeads;
    int  trail_step  = 0;
    int  speed_step  = 0;
    int  palette     = 0;
    bool auto_rotate = true;

    static float step_scale(int step) { return std::pow(2.0f, 0.5f * static_cast<float>(step)); }
    float trail_scale() const { return step_scale(trail_step); }
    float speed_scale() const { return step_scale(speed_step); }

    void fewer_leads()        { leads = std::max(leads - 1, kMinLeads); }
    void more_leads()         { leads = std::min(leads + 1, kMaxLeads); }
    void shorter_trails()     { trail_step = std::max(trail_step - 1, kMinTrailStep); }
    void longer_trails()      { trail_step = std::min(trail_step + 1, kMaxTrailStep); }
    void slower()             { speed_step = std::max(speed_step - 1, kMinSpeedStep); }
    void faster()             { speed_step = std::min(speed_step + 1, kMaxSpeedStep); }
    void next_palette()       { palette = (palette + 1) % kPaletteCount; }
    void toggle_auto_rotate() { auto_rotate = !auto_rotate; }
    void reset()              { *this = GeometryControls {}; }
};

// Palettes selectable with the C key. Palette 0 keeps each visual's own
// hue. The rainbow palette colours by the angle round the visual's axis.
struct ControlPalette {
    const char* name;
    float       hue;
    float       spread;      // hue step between consecutive leads
    float       saturation;  // 0 = white
    bool        rainbow;
};

inline constexpr ControlPalette kControlPalettes[GeometryControls::kPaletteCount] = {
    {"native",  0.0f,   0.016f, 1.0f,  false},
    {"rainbow", 0.0f,   0.0f,   1.0f,  true},
    {"fire",    0.035f, 0.022f, 1.0f,  false},
    {"ice",     0.56f,  0.018f, 0.55f, false},
    {"aurora",  0.36f,  0.055f, 1.0f,  false},
    {"mono",    0.0f,   0.0f,   0.0f,  false},
};

inline const ControlPalette& control_palette(int index) {
    const int n = GeometryControls::kPaletteCount;
    return kControlPalettes[((index % n) + n) % n];
}

} // namespace sonividens::render

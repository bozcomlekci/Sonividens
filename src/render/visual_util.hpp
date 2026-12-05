#pragma once

// Small helpers shared by the geometry visuals' audio mappings.

#include "render/geometry_controls.hpp"
#include "render/line_art.hpp"
#include "render/visualizer.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace sonividens::render::visual_util {

// Exponential approach of `current` toward `target` at `rate` per second.
inline float approach(float current, float target, float rate, float dt) {
    return current + (target - current) * (1.0f - std::exp(-rate * dt));
}

// Wall-clock step since the previous frame. A long gap means the visual was
// off screen: resume with a nominal frame instead of jumping.
inline float frame_dt(bool& has_time, double& last_time, double now) {
    float dt = 1.0f / 60.0f;
    if (has_time) {
        const double gap = now - last_time;
        if (gap > 0.0 && gap < 0.25) dt = static_cast<float>(gap);
    }
    has_time  = true;
    last_time = now;
    return dt;
}

// Number of leads (attractor points, epicycle circle groups, ...) the
// controls ask for.
inline int lead_count(const GeometryControls& c) {
    return std::clamp(c.leads, GeometryControls::kMinLeads, GeometryControls::kMaxLeads);
}

// Overall loudness, weighted toward the low end.
inline float loudness(const VisualUniforms& u) {
    return std::clamp(0.5f * u.bass_energy + 0.3f * u.mid_energy + 0.2f * u.high_energy, 0.0f, 1.0f);
}

// A bass hit changes a visual's figure at most every kMinChange seconds;
// without hits, the change comes after kIdleChange seconds anyway.
inline constexpr float kMinChange  = 20.0f;
inline constexpr float kIdleChange = 60.0f;
// A bass hit: the bass rises this far above its recent troughs (see
// HitDetector).
inline constexpr float kHitMargin = 0.25f;

// The five spectrum bands, cycled over palette slots.
inline float band_for_slot(const VisualUniforms& u, int slot) {
    switch (slot % 5) {
        case 0:  return u.band_sub_bass;
        case 1:  return u.band_bass;
        case 2:  return u.band_low_mid;
        case 3:  return u.band_mid;
        default: return std::max(u.band_presence, u.band_high);
    }
}

// The palette the controls select; palette 0 is the visual's own.
inline LinePalette palette_for(const GeometryControls& c, float native_hue, float native_spread) {
    const ControlPalette& p = control_palette(c.palette);
    if (c.palette == 0) return {native_hue, native_spread, p.saturation, false};
    return {p.hue, p.spread, p.saturation, p.rainbow};
}

// Backdrop halo colour under the selected palette. Native and rainbow keep
// the visual's own hue.
inline std::array<float, 3> accent_for(const GeometryControls& c, float native_hue) {
    const ControlPalette& p   = control_palette(c.palette);
    const bool            own = c.palette == 0 || p.rainbow;
    return hsv_to_rgb(own ? native_hue : p.hue, 0.6f * p.saturation, 1.0f);
}

// Detects hits in a signal such as the bass energy: jumps well above its
// recent troughs. The floor follows the signal down quickly and up slowly,
// so it rides the troughs between hits; a hit fires when the signal rises
// `margin` above it, and re-arms once the signal is back within half the
// margin. Unlike a fixed threshold, this works on dense music too, where
// the level never falls back far between hits.
struct HitDetector {
    float floor = 0.0f;
    bool  armed = true;
    bool fire(float value, float margin, float dt) {
        floor = approach(floor, value, value < floor ? 10.0f : 0.5f, dt);
        const float rise = value - floor;
        if (armed && rise > margin) {
            armed = false;
            return true;
        }
        if (rise < 0.5f * margin) armed = true;
        return false;
    }
};

} // namespace sonividens::render::visual_util

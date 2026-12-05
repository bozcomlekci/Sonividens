#pragma once

#include "audio/features.hpp"
#include "render/geometry_controls.hpp"

#include <array>
#include <string_view>

namespace sonividens::render {

// Cycle order: Transparent sphere first, SpectrumBars second, CRTScope third,
// the remaining middle shaders in their previous relative order, and the
// Earth sphere last.
enum class VisualShaderId {
    AudioSphereTransparent,
    SpectrumBars,
    CRTScope,
    PixelMosaic,
    AuroraRibbon,
    BloomTunnel,
    Kaleidoscope,
    PlasmaField,
    Mandelbrot2D,
    Mandelbrot3D,
    HalvorsenAttractor,
    LorenzAttractor,
    AizawaAttractor,
    ThomasAttractor,
    DadrasAttractor,
    FourierEpicycles,
    Harmonograph,
    PendulumFan,
    ChladniPlate,
    Phyllotaxis,
    ReactionDiffusion,
    SpectrumRidgeline,
    AudioSphereEarth
};

struct VisualUniforms {
    double  time_seconds   = 0.0;
    float   beat_pulse     = 0.0f;
    float   bass_energy    = 0.0f;
    float   mid_energy     = 0.0f;
    float   high_energy    = 0.0f;
    float   onset_strength = 0.0f;
    float   pixel_size     = 3.0f;
    float   warp_amount    = 0.0f;
    float   bloom_amount   = 0.0f;
    float   hue_shift      = 0.0f;
    float   vignette       = 0.2f;
    float   exit_button_alpha = 0.0f;
    float   rot_yaw        = 0.0f;
    float   rot_pitch      = 0.0f;
    float   show_background = 1.0f;  // 0.0 = paint bg pixels with colour key
    float   band_sub_bass  = 0.0f;
    float   band_bass      = 0.0f;
    float   band_low_mid   = 0.0f;
    float   band_mid       = 0.0f;
    float   band_presence  = 0.0f;
    float   band_high      = 0.0f;
    std::array<float, audio::kSpectrumBarCount> spectrum {};
    
    // CRT Scope History (64 samples for smooth propagation)
    std::array<float, 64> wave_history {};
    std::array<float, 64> freq_history {};
    std::array<float, 64> phase_history {};

    // Live controls (keys [ ] - = , . C T 0) for the attractor, math and
    // pattern visuals; render/live_controls.cpp says which use which keys.
    GeometryControls geometry {};
};

struct VisualState {
    VisualShaderId  shader   = VisualShaderId::AudioSphereTransparent;
    VisualUniforms  uniforms {};
};

class VisualizerDirector {
public:
    [[nodiscard]] VisualState evaluate(
        const audio::FeatureFrame&   frame,
        const audio::SectionMarker*  section,
        double                       time_seconds) const;
    [[nodiscard]] static std::string_view shader_name(VisualShaderId shader);
    [[nodiscard]] static std::string_view shader_path(VisualShaderId shader);
};

// Cycles through all shaders in declaration order.
[[nodiscard]] VisualShaderId next_shader(VisualShaderId current);
[[nodiscard]] VisualShaderId prev_shader(VisualShaderId current);
[[nodiscard]] VisualShaderId random_shader();

} // namespace sonividens::render

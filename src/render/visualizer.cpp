#include "render/visualizer.hpp"

#include <algorithm>
#include <random>

namespace sonividens::render {
namespace {

float clamp01(float value) {
    return std::clamp(value, 0.0f, 1.0f);
}

}

VisualState VisualizerDirector::evaluate(
    const audio::FeatureFrame&  frame,
    const audio::SectionMarker* section,
    double                      time_seconds) const
{
    VisualState state {};
    state.uniforms.time_seconds   = time_seconds;
    state.uniforms.beat_pulse     = clamp01(frame.beat_strength);
    state.uniforms.bass_energy    = clamp01((frame.bands.sub_bass + frame.bands.bass) * 1.10f);
    state.uniforms.mid_energy     = clamp01((frame.bands.low_mid + frame.bands.mid + frame.bands.presence) * 0.55f);
    state.uniforms.high_energy    = clamp01(frame.bands.high * 1.30f);
    state.uniforms.onset_strength = clamp01(frame.onset_strength * 1.40f);
    state.uniforms.band_sub_bass  = clamp01(frame.bands.sub_bass);
    state.uniforms.band_bass      = clamp01(frame.bands.bass);
    state.uniforms.band_low_mid   = clamp01(frame.bands.low_mid);
    state.uniforms.band_mid       = clamp01(frame.bands.mid);
    state.uniforms.band_presence  = clamp01(frame.bands.presence);
    state.uniforms.band_high      = clamp01(frame.bands.high);
    for (std::size_t i = 0; i < state.uniforms.spectrum.size(); ++i) {
        state.uniforms.spectrum[i] = clamp01(frame.spectrum[i]);
    }

    switch (section ? section->type : audio::SectionType::Unknown) {
        case audio::SectionType::Intro:
            state.shader                 = VisualShaderId::PixelMosaic;
            state.uniforms.pixel_size    = 7.0f - 3.5f * state.uniforms.beat_pulse;
            state.uniforms.warp_amount   = 0.015f + 0.03f  * state.uniforms.mid_energy;
            state.uniforms.bloom_amount  = 0.10f  + 0.15f  * state.uniforms.high_energy;
            state.uniforms.hue_shift     = 0.02f  + 0.05f  * state.uniforms.onset_strength;
            state.uniforms.vignette      = 0.28f;
            break;
        case audio::SectionType::Verse:
            state.shader                 = VisualShaderId::AuroraRibbon;
            state.uniforms.pixel_size    = 3.0f;
            state.uniforms.warp_amount   = 0.035f + 0.05f  * state.uniforms.mid_energy;
            state.uniforms.bloom_amount  = 0.14f  + 0.20f  * state.uniforms.high_energy;
            state.uniforms.hue_shift     = 0.08f  + 0.10f  * state.uniforms.mid_energy;
            state.uniforms.vignette      = 0.18f;
            break;
        case audio::SectionType::Chorus:
            state.shader                 = VisualShaderId::BloomTunnel;
            state.uniforms.pixel_size    = 2.0f + 2.0f * (1.0f - state.uniforms.high_energy);
            state.uniforms.warp_amount   = 0.06f  + 0.10f  * state.uniforms.bass_energy;
            state.uniforms.bloom_amount  = 0.30f  + 0.35f  * state.uniforms.beat_pulse;
            state.uniforms.hue_shift     = 0.12f  + 0.16f  * state.uniforms.onset_strength;
            state.uniforms.vignette      = 0.12f;
            break;
        case audio::SectionType::Breakdown:
            state.shader                 = VisualShaderId::CRTScope;
            state.uniforms.pixel_size    = 4.0f + 2.0f * (1.0f - state.uniforms.bass_energy);
            state.uniforms.warp_amount   = 0.02f  + 0.02f  * state.uniforms.high_energy;
            state.uniforms.bloom_amount  = 0.08f  + 0.10f  * state.uniforms.beat_pulse;
            state.uniforms.hue_shift     = 0.04f;
            state.uniforms.vignette      = 0.32f;
            break;
        default:
            // Default for the live-audio path (no section info). The cycle
            // starts on Transparent now -- Earth is the last entry.
            state.shader                 = VisualShaderId::AudioSphereTransparent;
            state.uniforms.pixel_size    = 5.0f - 3.0f * state.uniforms.beat_pulse;
            state.uniforms.warp_amount   = 0.04f  + 0.18f  * state.uniforms.bass_energy;
            state.uniforms.bloom_amount  = 0.20f  + 0.55f  * state.uniforms.beat_pulse;
            state.uniforms.hue_shift     = 0.10f  + 0.30f  * state.uniforms.onset_strength;
            state.uniforms.vignette      = 0.18f;
            break;
    }

    return state;
}

std::string_view VisualizerDirector::shader_name(VisualShaderId shader) {
    switch (shader) {
        case VisualShaderId::AudioSphereEarth:       return "audio_sphere_earth";
        case VisualShaderId::AudioSphereTransparent: return "audio_sphere_transparent";
        case VisualShaderId::PixelMosaic:  return "pixel_mosaic";
        case VisualShaderId::AuroraRibbon: return "aurora_ribbon";
        case VisualShaderId::BloomTunnel:  return "bloom_tunnel";
        case VisualShaderId::CRTScope:     return "crt_scope";
        case VisualShaderId::Kaleidoscope: return "kaleidoscope";
        case VisualShaderId::PlasmaField:  return "plasma_field";
        case VisualShaderId::SpectrumBars: return "spectrum_bars";
        case VisualShaderId::Mandelbrot2D:  return "mandelbrot_2d";
        case VisualShaderId::Mandelbrot3D:  return "mandelbrot_3d";
        case VisualShaderId::HalvorsenAttractor: return "halvorsen_attractor";
        case VisualShaderId::LorenzAttractor:    return "lorenz_attractor";
        case VisualShaderId::AizawaAttractor:    return "aizawa_attractor";
        case VisualShaderId::ThomasAttractor:    return "thomas_attractor";
        case VisualShaderId::DadrasAttractor:    return "dadras_attractor";
        case VisualShaderId::FourierEpicycles:   return "fourier_epicycles";
        case VisualShaderId::Harmonograph:       return "harmonograph";
        case VisualShaderId::PendulumFan:        return "pendulum_fan";
        case VisualShaderId::ChladniPlate:       return "chladni_plate";
        case VisualShaderId::Phyllotaxis:        return "phyllotaxis";
        case VisualShaderId::ReactionDiffusion:  return "reaction_diffusion";
        case VisualShaderId::SpectrumRidgeline:  return "spectrum_ridgeline";
    }
    return "audio_sphere_transparent";
}

std::string_view VisualizerDirector::shader_path(VisualShaderId shader) {
    switch (shader) {
        case VisualShaderId::AudioSphereEarth:       return "assets/shaders/audio_sphere_earth.frag";
        case VisualShaderId::AudioSphereTransparent: return "assets/shaders/audio_sphere_transparent.frag";
        case VisualShaderId::PixelMosaic:  return "assets/shaders/pixel_mosaic.frag";
        case VisualShaderId::AuroraRibbon: return "assets/shaders/aurora_ribbon.frag";
        case VisualShaderId::BloomTunnel:  return "assets/shaders/bloom_tunnel.frag";
        case VisualShaderId::CRTScope:     return "assets/shaders/crt_scope.frag";
        case VisualShaderId::Kaleidoscope: return "assets/shaders/kaleidoscope.frag";
        case VisualShaderId::PlasmaField:  return "assets/shaders/plasma_field.frag";
        case VisualShaderId::SpectrumBars: return "assets/shaders/spectrum_bars.frag";
        case VisualShaderId::Mandelbrot2D:  return "assets/shaders/mandelbrot_2d.frag";
        case VisualShaderId::Mandelbrot3D:  return "assets/shaders/mandelbrot_3d.frag";
        // Geometry visuals share one backdrop; GeometryVisuals draws the rest.
        case VisualShaderId::HalvorsenAttractor:
        case VisualShaderId::LorenzAttractor:
        case VisualShaderId::AizawaAttractor:
        case VisualShaderId::ThomasAttractor:
        case VisualShaderId::DadrasAttractor:
        case VisualShaderId::FourierEpicycles:
        case VisualShaderId::Harmonograph:
        case VisualShaderId::PendulumFan:        return "assets/shaders/line_art_backdrop.frag";
        case VisualShaderId::ChladniPlate:       return "assets/shaders/line_art_backdrop.frag";
        case VisualShaderId::Phyllotaxis:        return "assets/shaders/line_art_backdrop.frag";
        // Field visuals sample a texture the CPU fills (render/field_visuals.cpp).
        case VisualShaderId::ReactionDiffusion:  return "assets/shaders/reaction_diffusion.frag";
        case VisualShaderId::SpectrumRidgeline:  return "assets/shaders/spectrum_ridgeline.frag";
    }
    return "assets/shaders/audio_sphere_transparent.frag";
}

VisualShaderId next_shader(VisualShaderId current) {
    switch (current) {
        case VisualShaderId::AudioSphereTransparent: return VisualShaderId::SpectrumBars;
        case VisualShaderId::SpectrumBars:           return VisualShaderId::CRTScope;
        case VisualShaderId::CRTScope:               return VisualShaderId::PixelMosaic;
        case VisualShaderId::PixelMosaic:            return VisualShaderId::AuroraRibbon;
        case VisualShaderId::AuroraRibbon:           return VisualShaderId::BloomTunnel;
        case VisualShaderId::BloomTunnel:            return VisualShaderId::Kaleidoscope;
        case VisualShaderId::Kaleidoscope:           return VisualShaderId::PlasmaField;
        case VisualShaderId::PlasmaField:            return VisualShaderId::Mandelbrot2D;
        case VisualShaderId::Mandelbrot2D:           return VisualShaderId::Mandelbrot3D;
        case VisualShaderId::Mandelbrot3D:           return VisualShaderId::HalvorsenAttractor;
        case VisualShaderId::HalvorsenAttractor:     return VisualShaderId::LorenzAttractor;
        case VisualShaderId::LorenzAttractor:        return VisualShaderId::AizawaAttractor;
        case VisualShaderId::AizawaAttractor:        return VisualShaderId::ThomasAttractor;
        case VisualShaderId::ThomasAttractor:        return VisualShaderId::DadrasAttractor;
        case VisualShaderId::DadrasAttractor:        return VisualShaderId::FourierEpicycles;
        case VisualShaderId::FourierEpicycles:       return VisualShaderId::Harmonograph;
        case VisualShaderId::Harmonograph:           return VisualShaderId::PendulumFan;
        case VisualShaderId::PendulumFan:            return VisualShaderId::ChladniPlate;
        case VisualShaderId::ChladniPlate:           return VisualShaderId::Phyllotaxis;
        case VisualShaderId::Phyllotaxis:            return VisualShaderId::ReactionDiffusion;
        case VisualShaderId::ReactionDiffusion:      return VisualShaderId::SpectrumRidgeline;
        case VisualShaderId::SpectrumRidgeline:      return VisualShaderId::AudioSphereEarth;
        case VisualShaderId::AudioSphereEarth:       return VisualShaderId::AudioSphereTransparent;
    }
    return VisualShaderId::AudioSphereTransparent;
}

VisualShaderId prev_shader(VisualShaderId current) {
    switch (current) {
        case VisualShaderId::AudioSphereTransparent: return VisualShaderId::AudioSphereEarth;
        case VisualShaderId::SpectrumBars:           return VisualShaderId::AudioSphereTransparent;
        case VisualShaderId::CRTScope:               return VisualShaderId::SpectrumBars;
        case VisualShaderId::PixelMosaic:            return VisualShaderId::CRTScope;
        case VisualShaderId::AuroraRibbon:           return VisualShaderId::PixelMosaic;
        case VisualShaderId::BloomTunnel:            return VisualShaderId::AuroraRibbon;
        case VisualShaderId::Kaleidoscope:           return VisualShaderId::BloomTunnel;
        case VisualShaderId::PlasmaField:            return VisualShaderId::Kaleidoscope;
        case VisualShaderId::Mandelbrot2D:           return VisualShaderId::PlasmaField;
        case VisualShaderId::Mandelbrot3D:           return VisualShaderId::Mandelbrot2D;
        case VisualShaderId::HalvorsenAttractor:     return VisualShaderId::Mandelbrot3D;
        case VisualShaderId::LorenzAttractor:        return VisualShaderId::HalvorsenAttractor;
        case VisualShaderId::AizawaAttractor:        return VisualShaderId::LorenzAttractor;
        case VisualShaderId::ThomasAttractor:        return VisualShaderId::AizawaAttractor;
        case VisualShaderId::DadrasAttractor:        return VisualShaderId::ThomasAttractor;
        case VisualShaderId::FourierEpicycles:       return VisualShaderId::DadrasAttractor;
        case VisualShaderId::Harmonograph:           return VisualShaderId::FourierEpicycles;
        case VisualShaderId::PendulumFan:            return VisualShaderId::Harmonograph;
        case VisualShaderId::ChladniPlate:           return VisualShaderId::PendulumFan;
        case VisualShaderId::Phyllotaxis:            return VisualShaderId::ChladniPlate;
        case VisualShaderId::ReactionDiffusion:      return VisualShaderId::Phyllotaxis;
        case VisualShaderId::SpectrumRidgeline:      return VisualShaderId::ReactionDiffusion;
        case VisualShaderId::AudioSphereEarth:       return VisualShaderId::SpectrumRidgeline;
    }
    return VisualShaderId::AudioSphereTransparent;
}

VisualShaderId random_shader() {
    static std::mt19937 rng(std::random_device{}());
    static std::uniform_int_distribution<int> dist(
        static_cast<int>(VisualShaderId::AudioSphereTransparent),
        static_cast<int>(VisualShaderId::AudioSphereEarth));
    return static_cast<VisualShaderId>(dist(rng));
}

} // namespace sonividens::render

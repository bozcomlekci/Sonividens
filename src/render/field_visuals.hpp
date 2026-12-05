#pragma once

// The field visuals: a fragment shader shades a texture that the CPU fills
// every frame, so the whole screen is one simulation or data set. Like the
// geometry visuals, each is created the first time it is shown and only
// advances while on screen.

#include "render/field_texture.hpp"
#include "render/reaction_diffusion.hpp"
#include "render/spectrum_history.hpp"
#include "render/visual_util.hpp"
#include "render/visualizer.hpp"

#include <array>
#include <cstdint>
#include <memory>
#include <random>
#include <vector>

namespace sonividens::render {

// Gray-Scott reaction-diffusion (render/reaction_diffusion.*), shaded as a
// lit relief by assets/shaders/reaction_diffusion.frag. A slow outward zoom
// and swirl keep the pattern growing from the centre.
//   loudness (slow)   -> the regime: spots when quiet, then worms, then
//                        coral when loud
//   bass              -> growth speed and the outward flow
//   mids              -> how fast the swirl turns
//   bass hits         -> seed new growth; once 20 s have passed (or after
//                        60 s without hits), a hit also reverses the swirl
//                        and scatters a handful of seeds
//   beat, highs       -> rim glow and highlights (in the shader)
// Controls: , . speed, C palette, T swirl.
class ReactionDiffusionVisual {
public:
    static constexpr int   kWidth  = 256;  // cells, 16:9: 7.5 px each at 1080p
    static constexpr int   kHeight = 144;
    static constexpr float kHue    = 0.47f;  // teal, with warm rims

    ReactionDiffusionVisual();
    // Steps the simulation, uploads it, binds it to texture unit 0 and sets
    // the shader's uniforms on `program`, which must be in use.
    void prepare(const VisualUniforms& u, unsigned int program);
    const GrayScott& system() const { return sim_; }

    // The regime for a smoothed loudness `drive` (0..1): spots when quiet,
    // then worms, then coral in a full drop (see regime_rates).
    static GrayScottRates rates_for(float drive);

private:
    void update(const VisualUniforms& u, float dt);
    void scatter(int count);

    GrayScott                 sim_;
    FieldTexture              texture_;
    std::vector<std::uint8_t> bytes_;
    std::mt19937              rng_ {0x7e11u};
    visual_util::HitDetector  hits_;

    bool   has_time_     = false;
    double last_time_    = 0.0;
    float  drive_        = 0.24f;  // smoothed loudness: the regime (worms to start)
    float  bass_         = 0.0f;   // smoothed bass: speed and flow
    float  owed_         = 0.0f;   // fractional iterations carried to the next frame
    float  swirl_        = 1.0f;   // swirl direction
    float  since_drop_   = 0.0f;
    float  since_change_ = 0.0f;
    int    grow_left_    = 0;     // extra iterations still owed while the pattern grows in
};

// The spectrum's recent history as stacked ridgelines, the newest at the
// front, receding with mild perspective; each ridge hides the ones behind
// it (render/spectrum_history.*, assets/shaders/spectrum_ridgeline.frag).
//   spectrum   -> each new ridge: bass in the middle, highs toward the ends
//   highs      -> how jagged the new ridges are
//   beat       -> the front ridges swell and flash (in the shader)
//   bass       -> a glow on the horizon (in the shader)
// Controls: - = number of lines (16 - 128), , . scroll speed, C palette.
class SpectrumRidgelineVisual {
public:
    static constexpr int   kDefaultLines  = 64;
    static constexpr int   kMinLines      = 16;
    static constexpr float kRowsPerSecond = 24.0f;  // new ridges at speed 1x
    static constexpr float kHue           = 0.55f;  // pale ice blue

    // Lines shown for these controls: kDefaultLines scaled by the trail
    // setting, 16 - 128.
    static int line_count(const GeometryControls& c);

    // Adds the ridges due this frame, binds the history to texture unit 0
    // and sets the shader's uniforms on `program`, which must be in use.
    void prepare(const VisualUniforms& u, unsigned int program);
    const SpectrumHistory& history() const { return history_; }

private:
    using Bins = std::array<float, audio::kSpectrumBarCount>;

    SpectrumHistory history_;
    FieldTexture    texture_;
    Bins            smooth_ {};    // the spectrum, lightly smoothed
    Bins            previous_ {};  // ... as it was last frame
    Bins            bins_ {};      // scratch: one new ridge's spectrum
    bool            has_time_  = false;
    double          last_time_ = 0.0;
    float           phase_     = 0.0f;  // rows' worth of travel since the newest ridge arrived
};

class FieldVisuals {
public:
    static bool handles(VisualShaderId id);

    // Steps `id`'s simulation, binds its texture to unit 0 and sets its
    // uniforms on `program`, which must be in use. Call right before
    // drawing the fullscreen quad, and FieldTexture::unbind() after it.
    void prepare(VisualShaderId id, const VisualUniforms& u, unsigned int program);

private:
    std::unique_ptr<ReactionDiffusionVisual> reaction_;
    std::unique_ptr<SpectrumRidgelineVisual> ridgeline_;
};

} // namespace sonividens::render

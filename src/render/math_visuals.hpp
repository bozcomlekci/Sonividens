#pragma once

// The math geometry visuals: Fourier epicycles, a 3D harmonograph, a fan of
// double pendulums, a Chladni plate and a growing sunflower head. Each owns
// its simulation (render/epicycles.*, render/harmonograph.*,
// render/pendulum_fan.*, render/chladni.*, render/phyllotaxis.*), maps the
// audio onto it and draws through the shared LineArtRenderer. Like the attractors, they only
// advance while on screen and follow the live controls in
// VisualUniforms::geometry where these make sense.

#include "render/chladni.hpp"
#include "render/epicycles.hpp"
#include "render/harmonograph.hpp"
#include "render/line_art.hpp"
#include "render/pendulum_fan.hpp"
#include "render/phyllotaxis.hpp"
#include "render/visual_util.hpp"
#include "render/visualizer.hpp"

#include <array>
#include <cstddef>
#include <random>
#include <vector>

namespace sonividens::render {

// Fourier epicycles.
//   spectrum (32 bins) -> circle radii, live: low bins the big circles
//   bass + onsets      -> rotation speed
//   bass hit           -> once a figure has shown for 20 s, a new one
//                         (3- to 8-fold; star, polygon or organic); without
//                         hits, after 60 s
//   beat               -> pen size and glow
// Controls: [ ] four circles per step, - = trail (in turns), , . speed,
// T slow in-plane spin.
class EpicycleVisual {
public:
    static constexpr float kHue       = 0.06f;   // orange: circles red (sub-bass) .. amber (highs), pen gold
    static constexpr float kHueSpread = 0.024f;  // hue step between the palette slots

    EpicycleVisual();
    static int circle_count(const GeometryControls& controls);
    void render(const VisualUniforms& u, LineArtRenderer& art, int width, int height);
    const EpicycleSystem& system() const { return system_; }

private:
    void update(const VisualUniforms& u, float dt);
    void build(const VisualUniforms& u);

    EpicycleSystem                   system_;
    std::mt19937                     rng_ {0xe91cu};
    std::vector<LineVertex>          vertices_;
    std::vector<LineBatch>           batches_;
    std::vector<EpicycleSystem::Complex> joints_;
    std::vector<float>               radii_;
    std::vector<int>                 slots_;
    visual_util::HitDetector         hits_;

    bool   has_time_     = false;
    double last_time_    = 0.0;
    float  speed_        = 0.0f;
    float  reach_        = 0.0f;  // smoothed framing radius (0 = not framed yet)
    float  spin_         = 0.0f;
    float  since_figure_ = 0.0f;
    std::array<float, 12> lead_energy_ {};
};

// A 3D harmonograph.
//   loudness           -> how wide the pendulums swing: the bass pumps them
//                         up toward it, and without it they decay, so the
//                         figure spirals in
//   bass + onsets      -> speed
//   mids               -> detuning, i.e. how fast the rosette precesses
//   bass hit           -> once a ratio has shown for 20 s, a new one glides
//                         in; without hits, after 60 s
//   beat               -> pen size and glow
// Controls: - = trail, , . speed, T auto-rotation ([ ] do nothing).
class HarmonographVisual {
public:
    static constexpr float kHue       = 0.95f;  // rose
    static constexpr float kTrailTime = 30.0f;  // default trail, in time units

    HarmonographVisual();
    void render(const VisualUniforms& u, LineArtRenderer& art, int width, int height);
    const Harmonograph& system() const { return system_; }

private:
    static std::size_t trail_samples(const GeometryControls& controls);
    void update(const VisualUniforms& u, float dt);
    void build(const VisualUniforms& u);

    Harmonograph            system_;
    std::mt19937            rng_ {0x4a2bu};
    std::vector<LineVertex> vertices_;
    std::vector<LineBatch>  batches_;
    std::vector<float>      radii_;  // scratch: squared trail radii, for framing
    visual_util::HitDetector hits_;

    bool   has_time_     = false;
    double last_time_    = 0.0;
    float  speed_        = 0.0f;
    float  loud_         = 0.0f;
    float  mid_slow_     = 0.0f;
    float  auto_yaw_     = 0.0f;
    float  reach_        = 0.0f;  // smoothed framing radius (0 = not framed yet)
    float  since_ratios_ = 0.0f;
    std::array<float, 12> lead_energy_ {};
};

// A fan of double pendulums released almost together.
//   loudness           -> target energy (quiet: slow swings; loud: wild flips)
//   bass hits          -> kicks
//   bass hit           -> once they have scattered and 20 s have passed,
//                         gathers them back onto one pendulum (after 60 s
//                         without hits, the next time they have scattered)
//   bass               -> speed
// Controls: [ ] four pendulums per step, - = trail, , . speed (T does
// nothing: gravity points down).
class PendulumFanVisual {
public:
    static constexpr float kHue       = 0.58f;  // sky blue
    static constexpr float kHueRange  = 0.30f;  // hue spread across the fan
    static constexpr float kTrailTime = 1.5f;   // seconds of bob trail by default

    PendulumFanVisual();
    static int pendulum_count(const GeometryControls& controls);
    void render(const VisualUniforms& u, LineArtRenderer& art, int width, int height);
    const PendulumFan& system() const { return fan_; }

private:
    void update(const VisualUniforms& u, int count, float dt);
    void build(const VisualUniforms& u, int count);

    PendulumFan             fan_;
    std::vector<LineVertex> vertices_;
    std::vector<LineBatch>  batches_;
    std::vector<float>      overlap_;  // per trail sample: brightness share while pendulums overlap
    std::vector<Vec3f>      inner_, outer_;              // per pendulum: this frame's bobs ...
    std::vector<float>      inner_share_, outer_share_;  // ... and their brightness shares
    visual_util::HitDetector hits_;

    bool   has_time_   = false;
    double last_time_  = 0.0;
    float  speed_      = 1.0f;
    float  loud_       = 0.0f;
    float  since_sync_ = 0.0f;
    std::array<float, 12> lead_energy_ {};
};

// Chladni figures: sand on a vibrating square plate gathers on the nodal
// lines (render/chladni.*).
//   spectral centroid  -> the mode: the brighter the music, the finer the
//                         figure
//   bass hit           -> once a figure has shown for kDwell s, the plate
//                         glides into a new mode; without hits, after 60 s
//   loudness + beat    -> how hard the plate shakes: the sand dances in loud
//                         passages and settles into crisp lines when quiet
//   highs              -> shimmer: even the sand on the lines hops a little
// Controls: [ ] 2,000 grains per step, , . speed (- = and T do nothing).
class ChladniVisual {
public:
    static constexpr float kHue   = 0.12f;  // golden sand
    static constexpr float kDwell = 10.0f;  // seconds a figure shows at least: the sand settles in about two

    ChladniVisual();
    static int grain_count(const GeometryControls& controls);
    // The mode (index into ChladniPlate::modes()) for a spectral centroid
    // (0 = all bass .. 1 = all highs).
    static int mode_for(float centroid);
    // The spectral centroid of the 32 bars, 0..1; -1 in silence.
    static float centroid(const VisualUniforms& u);
    void render(const VisualUniforms& u, LineArtRenderer& art, int width, int height);
    const ChladniPlate& plate() const { return plate_; }

private:
    void update(const VisualUniforms& u, float dt);
    void build(const VisualUniforms& u);

    ChladniPlate             plate_;
    std::mt19937             rng_ {0xc1ad1u};
    std::vector<LineVertex>  vertices_;
    std::vector<LineBatch>   batches_;
    visual_util::HitDetector hits_;

    bool   has_time_   = false;
    double last_time_  = 0.0;
    float  loud_       = 0.0f;
    float  centroid_   = 0.35f;
    float  since_mode_ = 0.0f;
    std::array<float, 12> lead_energy_ {};
};

// A growing sunflower head (render/phyllotaxis.*).
//   bass        -> growth: seeds are born faster and stream outward
//   mids        -> twist: the head winds from even sunflower packing into
//                  spiral arms and spokes
//   spectrum    -> seeds swell and brighten by radius: bass at the centre,
//                  highs at the rim
//   bass hit    -> once 20 s have passed, another noble divergence angle
//                  for the seeds born from then on, so a new arrangement
//                  grows outward from the centre; without hits, after 60 s
//   beat        -> the seeds pulse
// Colours follow the spirals: neighbouring spirals get neighbouring hues.
// Controls: [ ] 250 seeds per step, , . growth speed, T slow spin
// (- = do nothing).
class PhyllotaxisVisual {
public:
    static constexpr float kHue       = 0.30f;   // leaf green
    static constexpr float kHueSpread = 0.040f;  // hue step between the palette slots
    // How far the mids detune the divergence angle (radians per seed).
    static constexpr float kMaxTwist = 0.0070f;  // about 0.4 deg

    PhyllotaxisVisual();
    static int seed_count(const GeometryControls& controls);
    void render(const VisualUniforms& u, LineArtRenderer& art, int width, int height);
    const Phyllotaxis& system() const { return system_; }
    float twist() const { return twist_; }

private:
    void update(const VisualUniforms& u, float dt);
    void build(const VisualUniforms& u);

    Phyllotaxis              system_;
    std::mt19937             rng_ {0x5eedu};
    std::vector<LineVertex>  vertices_;
    std::vector<LineBatch>   batches_;
    visual_util::HitDetector hits_;

    bool   has_time_     = false;
    double last_time_    = 0.0;
    float  growth_       = 0.0f;  // births per second
    float  mid_slow_     = 0.0f;
    float  twist_        = 0.0f;
    float  spin_         = 0.0f;
    float  reach_        = 0.0f;  // smoothed framing radius (0 = not framed yet)
    float  since_family_ = 0.0f;
    std::array<float, 12> lead_energy_ {};
};

} // namespace sonividens::render

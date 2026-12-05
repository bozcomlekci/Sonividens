#pragma once

#include "render/attractors.hpp"
#include "render/line_art.hpp"
#include "render/math_visuals.hpp"
#include "render/visualizer.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace sonividens::render {

// One strange-attractor visual: the simulation plus its audio mapping.
// VisualUniforms::geometry adds the live controls: number of leads, trail
// length, speed, palette and auto-rotation.
//   bass + onsets -> integration speed (the points rush on loud passages)
//   mids          -> the spec's parameter, swept inside its chaotic band
//   beat          -> head size and trail glow
//   onset + highs -> spark strength
//   sub-bass, bass, low-mid, mid, presence/high -> brightness of leads
//                    0..4 (repeating for further leads)
class AttractorVisual {
public:
    explicit AttractorVisual(AttractorKind kind);

    // Advances the simulation to `u.time_seconds` and draws over the
    // current framebuffer. Time spent on other visuals is skipped, not
    // fast-forwarded.
    void render(const VisualUniforms& u, LineArtRenderer& art, int width, int height);

    // The palette selected by `controls`.
    LinePalette palette(const GeometryControls& controls) const;
    const AttractorSystem& system() const { return system_; }

private:
    void update(const VisualUniforms& u);
    void build(const VisualUniforms& u);

    AttractorSystem         system_;
    std::vector<LineVertex> vertices_;
    std::vector<LineBatch>  batches_;

    bool   has_time_  = false;
    double last_time_ = 0.0;
    float  speed_     = 0.0f;
    float  mid_slow_  = 0.0f;
    float  auto_yaw_  = 0.0f;
    std::array<float, AttractorSystem::kMaxLeads> lead_energy_ {};
};

// Owns the shared line-art renderer and every geometry visual: the
// attractors and the math visuals (created lazily, the first time each is
// shown).
class GeometryVisuals {
public:
    GeometryVisuals();
    ~GeometryVisuals();
    GeometryVisuals(const GeometryVisuals&)            = delete;
    GeometryVisuals& operator=(const GeometryVisuals&) = delete;

    bool init(unsigned int line_art_program);
    bool ready() const { return art_.ready(); }

    static bool handles(VisualShaderId id);

    // Whether `id` uses the shared lead count ([ ]) and auto-rotation (T).
    // The harmonograph has a single pen, and the pendulum fan's gravity
    // points down, so App leaves those settings alone there.
    static bool uses_leads(VisualShaderId id);
    static bool uses_auto_rotate(VisualShaderId id);

    // One line describing the controls as `id` uses them, for the console.
    static std::string describe(VisualShaderId id, const GeometryControls& controls);

    // Palette colour for the backdrop halo.
    std::array<float, 3> accent(VisualShaderId id, const GeometryControls& controls) const;

    void render(VisualShaderId id, const VisualUniforms& u, int width, int height);

private:
    static std::optional<AttractorKind> attractor_kind(VisualShaderId id);
    AttractorVisual& attractor(AttractorKind kind);

    LineArtRenderer art_;
    std::array<std::unique_ptr<AttractorVisual>, kAttractorKindCount> attractors_;
    std::unique_ptr<EpicycleVisual>     epicycles_;
    std::unique_ptr<HarmonographVisual> harmonograph_;
    std::unique_ptr<PendulumFanVisual>  pendulum_fan_;
};

} // namespace sonividens::render

#include "render/geometry_visuals.hpp"

#include "render/gl.hpp"
#include "render/visual_util.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>

namespace sonividens::render {
namespace {

using visual_util::approach;
using visual_util::band_for_slot;
using visual_util::frame_dt;
using visual_util::lead_count;

constexpr float kFill = 0.88f;  // radius on screen of the 99th-percentile distance (unit sphere = 1)

static_assert(GeometryControls::kMaxLeads == AttractorSystem::kMaxLeads);

// Stable per-index brightness variation in [0.6, 1.0].
float dust_intensity(int p) {
    return 0.6f + 0.4f * static_cast<float>((static_cast<unsigned>(p) * 2654435761u) >> 28) / 15.0f;
}

} // namespace

// --- AttractorVisual ---------------------------------------------------------

AttractorVisual::AttractorVisual(AttractorKind kind)
    : system_(attractor_spec(kind)) {
    speed_ = system_.spec().base_speed;
    const std::size_t verts =
        static_cast<std::size_t>(AttractorSystem::kMaxLeads) * AttractorSystem::kTrailCapacity +
        static_cast<std::size_t>(AttractorSystem::kDustCount) * (AttractorSystem::kDustHistory * 2 - 1) +
        AttractorSystem::kMaxLeads + AttractorSystem::kMaxSparks;
    vertices_.reserve(verts);
}

LinePalette AttractorVisual::palette(const GeometryControls& controls) const {
    return visual_util::palette_for(controls, system_.spec().hue, 0.016f);
}

void AttractorVisual::update(const VisualUniforms& u) {
    const AttractorSpec& spec = system_.spec();
    const float dt = frame_dt(has_time_, last_time_, u.time_seconds);

    // Rise quickly on hits, relax slowly so motion doesn't stutter between beats.
    const float target = (spec.base_speed + spec.bass_speed * u.bass_energy + spec.onset_speed * u.onset_strength) *
                         u.geometry.speed_scale();
    speed_ = approach(speed_, target, target > speed_ ? 6.0f : 1.5f, dt);

    // Mids reshape the attractor slowly within its chaotic band.
    mid_slow_ = approach(mid_slow_, u.mid_energy, 0.6f, dt);
    const float m = std::clamp(mid_slow_, 0.0f, 1.0f);
    system_.set_param(spec.param_quiet + (spec.param_busy - spec.param_quiet) * m);

    const float spark_strength = std::clamp(0.35f + 0.9f * u.onset_strength + 0.4f * u.high_energy, 0.0f, 1.0f);
    system_.advance(speed_ * dt, dt, spark_strength, lead_count(u.geometry));

    if (u.geometry.auto_rotate) auto_yaw_ += dt * (0.10f + 0.20f * u.mid_energy);

    for (int i = 0; i < AttractorSystem::kMaxLeads; ++i) {
        lead_energy_[i] = approach(lead_energy_[i], std::clamp(band_for_slot(u, i), 0.0f, 1.0f), 8.0f, dt);
    }
}

void AttractorVisual::build(const VisualUniforms& u) {
    vertices_.clear();
    batches_.clear();
    const int leads = lead_count(u.geometry);
    auto range_from = [&](unsigned prim, LineMode mode, std::size_t first) {
        batches_.push_back({prim, mode, static_cast<int>(first), static_cast<int>(vertices_.size() - first)});
    };

    // Dust: short streaks between consecutive history samples, then a dot
    // at each particle.
    constexpr int   kH       = AttractorSystem::kDustHistory;
    constexpr float kAgeStep = 1.0f / static_cast<float>(kH - 1);
    std::size_t first = vertices_.size();
    for (int p = 0; p < AttractorSystem::kDustCount; ++p) {
        const float slot = static_cast<float>(p % leads);
        const float in   = dust_intensity(p);
        for (int h = 0; h + 1 < kH; ++h) {
            const Vec3f& a = system_.dust_point(p, h);
            const Vec3f& b = system_.dust_point(p, h + 1);
            vertices_.push_back({a.x, a.y, a.z, h * kAgeStep, slot, 1.0f, in});
            vertices_.push_back({b.x, b.y, b.z, (h + 1) * kAgeStep, slot, 1.0f, in});
        }
    }
    range_from(GL_LINES, LineMode::Dust, first);

    first = vertices_.size();
    for (int p = 0; p < AttractorSystem::kDustCount; ++p) {
        const Vec3f& a = system_.dust_point(p, 0);
        vertices_.push_back({a.x, a.y, a.z, 0.0f, static_cast<float>(p % leads), 1.6f, dust_intensity(p)});
    }
    range_from(GL_POINTS, LineMode::Dot, first);

    // Lead trails, oldest -> newest so age runs 1 -> 0 along each strip.
    const AttractorSpec& spec  = system_.spec();
    const std::size_t    total = system_.trail_size();
    const std::size_t    want  = static_cast<std::size_t>(spec.trail_time * u.geometry.trail_scale() / spec.trail_spacing);
    const std::size_t    n     = std::min(total, want);
    const float          inv   = n > 1 ? 1.0f / static_cast<float>(n - 1) : 0.0f;
    for (int l = 0; l < leads; ++l) {
        first = vertices_.size();
        for (std::size_t i = 0; i < n; ++i) {
            const Vec3f& p = system_.trail_point(l, total - n + i);
            vertices_.push_back({p.x, p.y, p.z, 1.0f - static_cast<float>(i) * inv, static_cast<float>(l), 1.0f, 1.0f});
        }
        range_from(GL_LINE_STRIP, LineMode::Trail, first);
    }

    // Sparks, then heads on top.
    first = vertices_.size();
    for (const auto& s : system_.sparks()) {
        const float t = s.age / AttractorSystem::kSparkLifetime;
        vertices_.push_back({s.position.x, s.position.y, s.position.z, t, static_cast<float>(s.lead),
                             (30.0f + 26.0f * t) * (0.7f + 0.5f * s.strength), s.strength});
    }
    range_from(GL_POINTS, LineMode::Spark, first);

    first = vertices_.size();
    const float head_size = 7.0f + 9.0f * u.beat_pulse;
    const float head_int  = 1.0f + 0.6f * u.onset_strength;
    for (int l = 0; l < leads; ++l) {
        const Vec3f& p = system_.lead(l);
        vertices_.push_back({p.x, p.y, p.z, 0.0f, static_cast<float>(l), head_size, head_int});
    }
    range_from(GL_POINTS, LineMode::Head, first);
}

void AttractorVisual::render(const VisualUniforms& u, LineArtRenderer& art, int width, int height) {
    update(u);
    build(u);

    const AttractorSpec& spec = system_.spec();
    LineArtFrame frame;
    frame.view        = orbit_view(spec.up_axis, auto_yaw_ + u.rot_yaw, spec.view_tilt + u.rot_pitch,
                                   kFill / std::max(system_.radius(), 1e-3f));
    frame.center      = system_.center();
    frame.palette     = palette(u.geometry);
    frame.hue_axis    = spec.up_axis;
    frame.lead_count  = lead_count(u.geometry);
    frame.lead_energy = lead_energy_;
    frame.hue_shift   = u.hue_shift;
    frame.beat        = u.beat_pulse;
    frame.bass        = u.bass_energy;
    frame.high        = u.high_energy;
    frame.transparent = u.show_background < 0.5f;
    art.draw(vertices_, batches_, frame, width, height);
}

// --- GeometryVisuals ---------------------------------------------------------

GeometryVisuals::GeometryVisuals()  = default;
GeometryVisuals::~GeometryVisuals() = default;

bool GeometryVisuals::init(unsigned int line_art_program) {
    return art_.init(line_art_program);
}

std::optional<AttractorKind> GeometryVisuals::attractor_kind(VisualShaderId id) {
    switch (id) {
        case VisualShaderId::HalvorsenAttractor: return AttractorKind::Halvorsen;
        case VisualShaderId::LorenzAttractor:    return AttractorKind::Lorenz;
        case VisualShaderId::AizawaAttractor:    return AttractorKind::Aizawa;
        case VisualShaderId::ThomasAttractor:    return AttractorKind::Thomas;
        case VisualShaderId::DadrasAttractor:    return AttractorKind::Dadras;
        default:                                 return std::nullopt;
    }
}

bool GeometryVisuals::handles(VisualShaderId id) {
    switch (id) {
        case VisualShaderId::FourierEpicycles:
        case VisualShaderId::Harmonograph:
        case VisualShaderId::PendulumFan: return true;
        default:                          return attractor_kind(id).has_value();
    }
}

bool GeometryVisuals::uses_leads(VisualShaderId id) {
    return id != VisualShaderId::Harmonograph;
}

bool GeometryVisuals::uses_auto_rotate(VisualShaderId id) {
    return id != VisualShaderId::PendulumFan;
}

std::string GeometryVisuals::describe(VisualShaderId id, const GeometryControls& controls) {
    std::ostringstream line;
    line << std::fixed << std::setprecision(2);
    if (id == VisualShaderId::FourierEpicycles) {
        line << "circles " << EpicycleVisual::circle_count(controls) << " | ";
    } else if (id == VisualShaderId::PendulumFan) {
        line << "pendulums " << PendulumFanVisual::pendulum_count(controls) << " | ";
    } else if (uses_leads(id)) {
        line << "points " << lead_count(controls) << " | ";
    }
    line << "trails " << controls.trail_scale() << "x | speed " << controls.speed_scale() << "x | palette "
         << control_palette(controls.palette).name;
    if (uses_auto_rotate(id)) line << " | auto-rotate " << (controls.auto_rotate ? "on" : "off");
    return line.str();
}

AttractorVisual& GeometryVisuals::attractor(AttractorKind kind) {
    auto& slot = attractors_[static_cast<std::size_t>(kind)];
    if (!slot) slot = std::make_unique<AttractorVisual>(kind);
    return *slot;
}

std::array<float, 3> GeometryVisuals::accent(VisualShaderId id, const GeometryControls& controls) const {
    switch (id) {
        case VisualShaderId::FourierEpicycles: return visual_util::accent_for(controls, EpicycleVisual::kHue);
        case VisualShaderId::Harmonograph:     return visual_util::accent_for(controls, HarmonographVisual::kHue);
        case VisualShaderId::PendulumFan:      return visual_util::accent_for(controls, PendulumFanVisual::kHue);
        default: break;
    }
    if (const auto kind = attractor_kind(id)) {
        return visual_util::accent_for(controls, attractor_spec(*kind).hue);
    }
    return {0.35f, 0.4f, 1.0f};
}

void GeometryVisuals::render(VisualShaderId id, const VisualUniforms& u, int width, int height) {
    if (!art_.ready()) return;
    switch (id) {
        case VisualShaderId::FourierEpicycles:
            if (!epicycles_) epicycles_ = std::make_unique<EpicycleVisual>();
            epicycles_->render(u, art_, width, height);
            return;
        case VisualShaderId::Harmonograph:
            if (!harmonograph_) harmonograph_ = std::make_unique<HarmonographVisual>();
            harmonograph_->render(u, art_, width, height);
            return;
        case VisualShaderId::PendulumFan:
            if (!pendulum_fan_) pendulum_fan_ = std::make_unique<PendulumFanVisual>();
            pendulum_fan_->render(u, art_, width, height);
            return;
        default: break;
    }
    if (const auto kind = attractor_kind(id)) {
        attractor(*kind).render(u, art_, width, height);
    }
}

} // namespace sonividens::render

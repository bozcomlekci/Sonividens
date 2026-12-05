#include "render/math_visuals.hpp"

#include "audio/features.hpp"
#include "render/gl.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstddef>

namespace sonividens::render {
namespace {

using visual_util::approach;
using visual_util::band_for_slot;
using visual_util::frame_dt;
using visual_util::kHitMargin;
using visual_util::kIdleChange;
using visual_util::kMinChange;
using visual_util::lead_count;
using visual_util::loudness;

constexpr float kTwoPi = 6.28318530717959f;
constexpr float kFill  = 0.88f;  // on-screen radius of each visual's framing radius (unit sphere = 1)

// The frame fields every math visual sets the same way.
LineArtFrame base_frame(const VisualUniforms& u) {
    LineArtFrame frame;
    frame.hue_shift   = u.hue_shift;
    frame.beat        = u.beat_pulse;
    frame.bass        = u.bass_energy;
    frame.high        = u.high_energy;
    frame.transparent = u.show_background < 0.5f;
    return frame;
}

// Appends vertices and groups them into draw batches.
class Mesh {
public:
    Mesh(std::vector<LineVertex>& vertices, std::vector<LineBatch>& batches)
        : vertices_(vertices), batches_(batches) {
        vertices_.clear();
        batches_.clear();
    }
    void begin() { first_ = vertices_.size(); }
    void end(unsigned primitive, LineMode mode) {
        batches_.push_back({primitive, mode, static_cast<int>(first_), static_cast<int>(vertices_.size() - first_)});
    }
    void add(const Vec3f& p, float age, int lead, float size, float intensity) {
        vertices_.push_back({p.x, p.y, p.z, age, static_cast<float>(lead), size, intensity});
    }
    // With a fractional palette slot: a hue between two slots' hues.
    void add_hue(const Vec3f& p, float age, float slot, float size, float intensity) {
        vertices_.push_back({p.x, p.y, p.z, age, slot, size, intensity});
    }

private:
    std::vector<LineVertex>& vertices_;
    std::vector<LineBatch>&  batches_;
    std::size_t              first_ = 0;
};

// --- epicycle helpers ---

constexpr int kBandSlots = 5;           // palette slots 0..4: the five spectrum bands
constexpr int kPenSlot   = kBandSlots;  // slot 5: the pen, its trail and the ghost curve

// The spectrum bar that drives circle `slot` of `circles`: the circles
// share out the 32 bars, low bars to the big circles.
int spectrum_bar(int slot, int circles) {
    constexpr int bars = static_cast<int>(audio::kSpectrumBarCount);
    return std::min(bars - 1, slot * bars / std::max(circles, 1));
}

// The band slot of a spectrum bar. The 32 bars are log-spaced over 30 Hz ..
// 16 kHz: 0-3 sub-bass (< 60 Hz), 4-10 bass (< 250 Hz), 11-14 low mids
// (< 500 Hz), 15-21 mids (< 2 kHz), 22+ presence and highs.
int band_of_bar(int bar) {
    return bar < 4 ? 0 : bar < 11 ? 1 : bar < 15 ? 2 : bar < 22 ? 3 : 4;
}

constexpr float kEpicycleTrailIntensity = 4.0f;

// --- harmonograph helpers ---

constexpr float kHarmonographMinReach       = 0.6f;  // the view never frames less than this radius
constexpr float kHarmonographTilt           = 1.15f;  // the rosette plane, tilted ~25 deg off face-on
constexpr float kHarmonographTrailIntensity = 2.4f;

// --- pendulum fan helpers ---

constexpr float kFanReach         = 2.05f;  // both arms (length 1 each) plus the bob
constexpr float kSamplesPerSecond = 1.0f / (PendulumFan::kStep * PendulumFan::kStepsPerSample);
constexpr float kFanTrailIntensity = 2.6f;
constexpr float kRodIntensity      = 0.9f;
// Pendulums closer than this (a couple of pixels at 1080p) read as one line.
constexpr float kResolve = 0.012f;
// Pendulums drawn on top of each other add up to this many pendulums'
// brightness: brighter than one, so the bundle stands out, but not white.
constexpr float kStackGlow = 2.5f;

float distance(const Vec3f& a, const Vec3f& b) {
    const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

// Additive blending stacks pendulums drawn on top of each other into a white
// blur, so those that overlap share the brightness of kStackGlow. The
// pendulums start in order along the fan, so pendulum i's overlap shows in
// the gap to its neighbours i - 1 and i + 1: the share runs from
// kStackGlow / count where they coincide to 1 once they are kResolve apart.
template <typename PointAt>
float overlap_share(int i, int count, PointAt&& at) {
    float sum = 0.0f;
    int   n   = 0;
    if (i > 0)         { sum += distance(at(i), at(i - 1)); ++n; }
    if (i + 1 < count) { sum += distance(at(i), at(i + 1)); ++n; }
    if (n == 0) return 1.0f;
    const float floor = std::min(kStackGlow / static_cast<float>(count), 1.0f);
    return std::clamp(sum / static_cast<float>(n) / kResolve, floor, 1.0f);
}

} // namespace

// --- EpicycleVisual ----------------------------------------------------------

EpicycleVisual::EpicycleVisual()
    : system_(5, 4 * GeometryControls::kDefaultLeads, 0x5e1cu) {
    vertices_.reserve(EpicycleSystem::kCurveSamples + 2 * EpicycleSystem::kMaxCircles * (2 * 72 + 2) +
                      EpicycleSystem::kTrailCapacity + 8);
    // Trace one full turn up front, so the figure is whole when first shown.
    for (int i = 0; i < 4; ++i) system_.advance(0.25f);
}

int EpicycleVisual::circle_count(const GeometryControls& controls) {
    return std::clamp(4 * lead_count(controls), 4, EpicycleSystem::kMaxCircles);
}

void EpicycleVisual::update(const VisualUniforms& u, float dt) {
    // Four circles per lead step; the spectrum sets their radii.
    const int circles = circle_count(u.geometry);
    if (circles != system_.circle_count()) system_.set_circle_count(circles);
    std::array<float, EpicycleSystem::kMaxCircles> drive {};
    for (int k = 0; k < circles; ++k) {
        drive[static_cast<std::size_t>(k)] = u.spectrum[static_cast<std::size_t>(spectrum_bar(k, circles))];
    }
    system_.update(drive.data(), circles, dt);

    // A bass hit starts a new figure: another symmetry, another style.
    since_figure_ += dt;
    const bool hit = hits_.fire(u.bass_energy, kHitMargin, dt);
    if ((hit && since_figure_ >= kMinChange) || since_figure_ >= kIdleChange) {
        std::uniform_int_distribution<int> pick_symmetry(3, 7);
        int m = pick_symmetry(rng_);
        if (m >= system_.symmetry()) ++m;  // 3..8, never the current one
        std::uniform_int_distribution<int> pick_style(0, 2);
        system_.new_figure(m, static_cast<EpicycleSystem::Style>(pick_style(rng_)));
        since_figure_ = 0.0f;
    }

    // Bass and onsets turn the circles faster.
    const float target = (0.05f + 0.15f * u.bass_energy + 0.06f * u.onset_strength) * u.geometry.speed_scale();
    speed_ = approach(speed_, target, target > speed_ ? 6.0f : 1.5f, dt);
    system_.advance(speed_ * dt);

    if (u.geometry.auto_rotate) spin_ = std::fmod(spin_ + dt * (0.05f + 0.10f * u.mid_energy), kTwoPi);

    // Frame what is drawn: the curve and every circle of the chain. Grow
    // quickly, shrink slowly, so the view doesn't breathe as the chain turns.
    system_.chain(joints_, radii_, slots_);
    float reach = 0.0f;
    for (const auto& z : system_.curve()) reach = std::max(reach, std::abs(z));
    for (std::size_t i = 0; i < radii_.size(); ++i) reach = std::max(reach, std::abs(joints_[i]) + radii_[i]);
    reach_ = reach_ <= 0.0f ? reach : approach(reach_, reach, reach > reach_ ? 3.0f : 0.25f, dt);

    for (int i = 0; i < kBandSlots; ++i) {
        lead_energy_[static_cast<std::size_t>(i)] =
            approach(lead_energy_[static_cast<std::size_t>(i)], std::clamp(band_for_slot(u, i), 0.0f, 1.0f), 8.0f, dt);
    }
    lead_energy_[kPenSlot] = approach(lead_energy_[kPenSlot], loudness(u), 8.0f, dt);
}

void EpicycleVisual::build(const VisualUniforms& u) {
    Mesh mesh(vertices_, batches_);
    const EpicycleSystem::Complex spin = std::polar(1.0f, spin_);
    auto add = [&](EpicycleSystem::Complex z, float age, int slot, float size, float intensity) {
        z *= spin;
        mesh.add({z.real(), z.imag(), 0.0f}, age, slot, size, intensity);
    };
    const int circles = system_.circle_count();
    auto band = [&](std::size_t i) { return band_of_bar(spectrum_bar(slots_[i], circles)); };

    // Ghost of the closed curve the circles trace with their radii right now.
    const auto& curve = system_.curve();
    mesh.begin();
    for (const auto& z : curve) add(z, 0.0f, kPenSlot, 1.0f, 0.35f);
    add(curve.front(), 0.0f, kPenSlot, 1.0f, 0.35f);
    mesh.end(GL_LINE_STRIP, LineMode::Guide);

    // The circles, each centred on the rim of the one before, coloured by
    // the band that drives them.
    mesh.begin();
    for (std::size_t i = 0; i < radii_.size(); ++i) {
        const float r        = radii_[i];
        const int   b        = band(i);
        const int   segments = std::clamp(static_cast<int>(160.0f * r / std::max(reach_, 1e-3f)), 12, 72);
        EpicycleSystem::Complex prev = joints_[i] + r;
        for (int s = 1; s <= segments; ++s) {
            const EpicycleSystem::Complex next =
                joints_[i] + std::polar(r, kTwoPi * static_cast<float>(s) / static_cast<float>(segments));
            add(prev, 0.0f, b, 1.0f, 0.4f);
            add(next, 0.0f, b, 1.0f, 0.4f);
            prev = next;
        }
    }
    mesh.end(GL_LINES, LineMode::Guide);

    // The arms from centre to pen, and their joints.
    if (!radii_.empty()) {
        mesh.begin();
        for (std::size_t i = 0; i < joints_.size(); ++i) add(joints_[i], 0.0f, band(i == 0 ? 0 : i - 1), 1.0f, 0.9f);
        mesh.end(GL_LINE_STRIP, LineMode::Guide);

        mesh.begin();
        for (std::size_t i = 1; i + 1 < joints_.size(); ++i) add(joints_[i], 0.0f, band(i - 1), 2.5f, 1.0f);
        mesh.end(GL_POINTS, LineMode::Dot);
    }

    // The pen's trail, oldest first, ending at the pen.
    const std::size_t total = system_.trail_size();
    const std::size_t want =
        static_cast<std::size_t>(static_cast<float>(EpicycleSystem::kSamplesPerTurn) * u.geometry.trail_scale());
    const std::size_t n   = std::min(total, want);
    const float       inv = n > 0 ? 1.0f / static_cast<float>(n) : 0.0f;
    mesh.begin();
    for (std::size_t i = 0; i < n; ++i) {
        add(system_.trail_point(total - n + i), 1.0f - static_cast<float>(i) * inv, kPenSlot, 1.0f,
            kEpicycleTrailIntensity);
    }
    add(system_.pen(), 0.0f, kPenSlot, 1.0f, kEpicycleTrailIntensity);
    mesh.end(GL_LINE_STRIP, LineMode::Trail);

    mesh.begin();
    add(system_.pen(), 0.0f, kPenSlot, 8.0f + 8.0f * u.beat_pulse, 1.0f + 0.6f * u.onset_strength);
    mesh.end(GL_POINTS, LineMode::Head);
}

void EpicycleVisual::render(const VisualUniforms& u, LineArtRenderer& art, int width, int height) {
    update(u, frame_dt(has_time_, last_time_, u.time_seconds));
    build(u);

    LineArtFrame frame = base_frame(u);
    frame.view        = plane_view(u.rot_yaw, u.rot_pitch, kFill / std::max(reach_, 1e-3f));
    frame.palette     = visual_util::palette_for(u.geometry, kHue, kHueSpread);
    frame.hue_axis    = {0.0f, 0.0f, 1.0f};
    frame.lead_count  = kBandSlots + 1;
    frame.lead_energy = lead_energy_;
    art.draw(vertices_, batches_, frame, width, height);
}

// --- HarmonographVisual ------------------------------------------------------

std::size_t HarmonographVisual::trail_samples(const GeometryControls& controls) {
    return static_cast<std::size_t>(kTrailTime / Harmonograph::kSampleSpacing * controls.trail_scale());
}

HarmonographVisual::HarmonographVisual()
    : system_(0x4a2bu) {
    vertices_.reserve(Harmonograph::kTrailCapacity + 8);
    // Draw a full trail up front (the swings spiralling in from the
    // release), so the figure is whole when first shown.
    for (float t = 0.0f; t < kTrailTime; t += 0.5f) system_.advance(0.5f);
}

void HarmonographVisual::update(const VisualUniforms& u, float dt) {
    const float target = (0.9f + 1.4f * u.bass_energy + 0.5f * u.onset_strength) * u.geometry.speed_scale();
    speed_ = approach(speed_, target, target > speed_ ? 6.0f : 1.5f, dt);

    // Mids pull the pendulums off their exact ratios, so the knot precesses.
    mid_slow_ = approach(mid_slow_, u.mid_energy, 0.6f, dt);
    system_.set_detune(0.25f + 0.75f * std::clamp(mid_slow_, 0.0f, 1.0f));

    // Loudness sets how wide the pendulums swing; the bass (mostly the
    // kicks) pumps them toward it, and without it they decay, so the
    // figure spirals in.
    loud_ = approach(loud_, loudness(u), 1.0f, dt);
    system_.drive(0.3f + 0.7f * loud_, 8.0f * std::clamp(u.bass_energy, 0.0f, 1.0f));

    // A bass hit brings in new frequency ratios.
    since_ratios_ += dt;
    const bool hit = hits_.fire(u.bass_energy, kHitMargin, dt);
    if ((hit && since_ratios_ >= kMinChange) || since_ratios_ >= kIdleChange) {
        std::uniform_int_distribution<int> step(1, Harmonograph::kRatioSetCount - 1);
        system_.set_ratios(system_.ratios() + step(rng_));
        since_ratios_ = 0.0f;
    }

    system_.advance(speed_ * dt);

    // Frame the bulk of the drawn trail (its 90th-percentile radius; the
    // oldest, widest loops are faint). Grow quickly and shrink slowly, so
    // the view eases in only after the figure has spiralled in.
    const std::size_t total = system_.trail_size();
    const std::size_t n     = std::min(total, trail_samples(u.geometry));
    float reach = kHarmonographMinReach;
    if (n > 0) {
        radii_.resize(n);
        for (std::size_t i = 0; i < n; ++i) {
            const Vec3f& p = system_.trail_point(total - n + i);
            radii_[i]      = p.x * p.x + p.y * p.y + p.z * p.z;
        }
        const auto at = radii_.begin() + static_cast<std::ptrdiff_t>(n * 9 / 10);
        std::nth_element(radii_.begin(), at, radii_.end());
        reach = std::max(reach, std::sqrt(*at));
    }
    reach_ = reach_ <= 0.0f ? reach : approach(reach_, reach, reach > reach_ ? 2.0f : 0.2f, dt);

    if (u.geometry.auto_rotate) auto_yaw_ = std::fmod(auto_yaw_ + dt * (0.12f + 0.20f * u.mid_energy), kTwoPi);
    for (float& e : lead_energy_) e = approach(e, loudness(u), 8.0f, dt);
}

void HarmonographVisual::build(const VisualUniforms& u) {
    Mesh mesh(vertices_, batches_);
    const std::size_t total = system_.trail_size();
    const std::size_t n     = std::min(total, trail_samples(u.geometry));
    const float       inv   = n > 0 ? 1.0f / static_cast<float>(n) : 0.0f;
    mesh.begin();
    for (std::size_t i = 0; i < n; ++i) {
        mesh.add(system_.trail_point(total - n + i), 1.0f - static_cast<float>(i) * inv, 0, 1.0f,
                 kHarmonographTrailIntensity);
    }
    mesh.add(system_.pen(), 0.0f, 0, 1.0f, kHarmonographTrailIntensity);
    mesh.end(GL_LINE_STRIP, LineMode::Trail);

    mesh.begin();
    mesh.add(system_.pen(), 0.0f, 0, 7.0f + 8.0f * u.beat_pulse, 1.0f + 0.6f * u.onset_strength);
    mesh.end(GL_POINTS, LineMode::Head);
}

void HarmonographVisual::render(const VisualUniforms& u, LineArtRenderer& art, int width, int height) {
    update(u, frame_dt(has_time_, last_time_, u.time_seconds));
    build(u);

    LineArtFrame frame = base_frame(u);
    // Spin about the rosette's axis (z) like a turntable, seen from above.
    frame.view        = orbit_view({0.0f, 0.0f, 1.0f}, auto_yaw_ + u.rot_yaw, kHarmonographTilt + u.rot_pitch,
                                   kFill / std::max(reach_, kHarmonographMinReach));
    frame.palette     = visual_util::palette_for(u.geometry, kHue, 0.016f);
    frame.hue_axis    = {0.0f, 0.0f, 1.0f};
    frame.lead_count  = 1;
    frame.lead_energy = lead_energy_;
    art.draw(vertices_, batches_, frame, width, height);
}

// --- PendulumFanVisual -------------------------------------------------------

PendulumFanVisual::PendulumFanVisual()
    : fan_(2.2f, 2.4f) {
    vertices_.reserve(static_cast<std::size_t>(PendulumFan::kMaxPendulums) * (PendulumFan::kTrailCapacity + 8) + 8);
}

int PendulumFanVisual::pendulum_count(const GeometryControls& controls) {
    return std::clamp(4 * lead_count(controls), 4, PendulumFan::kMaxPendulums);
}

void PendulumFanVisual::update(const VisualUniforms& u, int count, float dt) {
    // Loudness sets the energy the pendulums settle to: quiet music swings
    // them gently, loud music flips them over the top.
    loud_ = approach(loud_, loudness(u), 1.5f, dt);
    fan_.set_thermostat(-1.0f + 26.0f * loud_, 0.6f);

    // Bass hits kick them; once they have scattered, a hit gathers them
    // back onto one.
    since_sync_ += dt;
    const bool hit = hits_.fire(u.bass_energy, kHitMargin, dt);
    if (((hit && since_sync_ >= kMinChange) || since_sync_ >= kIdleChange) && fan_.spread(count) > 0.5f) {
        fan_.resync();
        since_sync_ = 0.0f;
    } else if (hit) {
        fan_.kick(0.2f + 0.3f * std::clamp(u.bass_energy, 0.0f, 1.0f));
    }

    const float target = (1.0f + 0.4f * u.bass_energy) * u.geometry.speed_scale();
    speed_ = approach(speed_, target, target > speed_ ? 6.0f : 1.5f, dt);
    fan_.advance(speed_ * dt);

    for (float& e : lead_energy_) e = approach(e, loud_, 8.0f, dt);
}

void PendulumFanVisual::build(const VisualUniforms& u, int count) {
    Mesh mesh(vertices_, batches_);
    const auto pendulums = static_cast<std::size_t>(count);

    // Trails, oldest first, ending at each bob, with the overlap shares.
    const std::size_t total = fan_.trail_size();
    const std::size_t want  = static_cast<std::size_t>(kTrailTime * kSamplesPerSecond * u.geometry.trail_scale());
    const std::size_t n     = std::min(total, want);
    const float       inv   = n > 0 ? 1.0f / static_cast<float>(n) : 0.0f;
    overlap_.resize(pendulums * (n + 1));
    for (std::size_t j = 0; j < n; ++j) {
        auto at = [&](int i) -> const Vec3f& { return fan_.trail_point(i, total - n + j); };
        for (int i = 0; i < count; ++i) overlap_[static_cast<std::size_t>(i) * (n + 1) + j] = overlap_share(i, count, at);
    }
    inner_.resize(pendulums);
    outer_.resize(pendulums);
    for (int i = 0; i < count; ++i) {
        inner_[static_cast<std::size_t>(i)] = PendulumFan::inner_bob(fan_.state(i));
        outer_[static_cast<std::size_t>(i)] = PendulumFan::outer_bob(fan_.state(i));
    }
    inner_share_.resize(pendulums);
    outer_share_.resize(pendulums);
    for (int i = 0; i < count; ++i) {
        inner_share_[static_cast<std::size_t>(i)] =
            overlap_share(i, count, [&](int k) -> const Vec3f& { return inner_[static_cast<std::size_t>(k)]; });
        outer_share_[static_cast<std::size_t>(i)] =
            overlap_share(i, count, [&](int k) -> const Vec3f& { return outer_[static_cast<std::size_t>(k)]; });
        overlap_[static_cast<std::size_t>(i) * (n + 1) + n] = outer_share_[static_cast<std::size_t>(i)];
    }

    for (int i = 0; i < count; ++i) {
        const std::size_t row = static_cast<std::size_t>(i) * (n + 1);
        mesh.begin();
        for (std::size_t j = 0; j < n; ++j) {
            mesh.add(fan_.trail_point(i, total - n + j), 1.0f - static_cast<float>(j) * inv, i, 1.0f,
                     kFanTrailIntensity * overlap_[row + j]);
        }
        mesh.add(outer_[static_cast<std::size_t>(i)], 0.0f, i, 1.0f, kFanTrailIntensity * overlap_[row + n]);
        mesh.end(GL_LINE_STRIP, LineMode::Trail);
    }

    // Rods: every inner rod starts at the pivot, so that end always shares.
    const float pivot_share = std::min(kStackGlow / static_cast<float>(count), 1.0f);
    mesh.begin();
    for (int i = 0; i < count; ++i) {
        const auto k = static_cast<std::size_t>(i);
        mesh.add({0.0f, 0.0f, 0.0f}, 0.0f, i, 1.0f, kRodIntensity * pivot_share);
        mesh.add(inner_[k], 0.0f, i, 1.0f, kRodIntensity * inner_share_[k]);
        mesh.add(inner_[k], 0.0f, i, 1.0f, kRodIntensity * inner_share_[k]);
        mesh.add(outer_[k], 0.0f, i, 1.0f, kRodIntensity * outer_share_[k]);
    }
    mesh.end(GL_LINES, LineMode::Guide);

    mesh.begin();
    for (int i = 0; i < count; ++i) {
        const auto k = static_cast<std::size_t>(i);
        mesh.add(inner_[k], 0.0f, i, 5.0f, inner_share_[k]);
    }
    const float bob_size = 7.0f + 6.0f * u.beat_pulse;
    const float bob_int  = 1.0f + 0.6f * u.onset_strength;
    for (int i = 0; i < count; ++i) {
        const auto k = static_cast<std::size_t>(i);
        mesh.add(outer_[k], 0.0f, i, bob_size, bob_int * outer_share_[k]);
    }
    mesh.add({0.0f, 0.0f, 0.0f}, 0.0f, count / 2, 6.0f, 0.8f);
    mesh.end(GL_POINTS, LineMode::Head);
}

void PendulumFanVisual::render(const VisualUniforms& u, LineArtRenderer& art, int width, int height) {
    const int count = pendulum_count(u.geometry);
    update(u, count, frame_dt(has_time_, last_time_, u.time_seconds));
    build(u, count);

    // The palette's hue range spans the fan whatever its size: the per-lead
    // step is scaled from 12 leads to `count`.
    LinePalette palette = visual_util::palette_for(u.geometry, kHue, kHueRange / 11.0f);
    palette.hue_spread *= 11.0f / static_cast<float>(std::max(count - 1, 1));

    LineArtFrame frame = base_frame(u);
    frame.view        = plane_view(u.rot_yaw, u.rot_pitch, kFill / kFanReach);
    frame.palette     = palette;
    frame.hue_axis    = {0.0f, 0.0f, 1.0f};
    frame.lead_count  = count;
    frame.lead_energy = lead_energy_;
    art.draw(vertices_, batches_, frame, width, height);
}

// --- ChladniVisual -----------------------------------------------------------

namespace {

constexpr int   kChladniSlots     = 6;      // palette slots, by how much the plate moves under a grain
constexpr float kChladniHueSpread = 0.02f;
constexpr float kChladniGlide     = 1.5f;   // seconds a change of mode takes
constexpr float kPlateRim         = 1.03f;  // the drawn rim, just outside the sand
constexpr float kPlateReach       = 1.08f;  // framing radius: the plate's half width, plus a margin
// The spectral centroids that pick the first and the last mode.
constexpr float kCentroidLow  = 0.15f;
constexpr float kCentroidHigh = 0.50f;

} // namespace

ChladniVisual::ChladniVisual()
    : plate_(grain_count(GeometryControls {}), 0xc1ad1u) {
    vertices_.reserve(static_cast<std::size_t>(ChladniPlate::kMaxGrains) * 3 + 16);
    plate_.set_mode(mode_for(centroid_), 0.0f);
}

int ChladniVisual::grain_count(const GeometryControls& controls) {
    return std::clamp(2000 * lead_count(controls), 2000, ChladniPlate::kMaxGrains);
}

float ChladniVisual::centroid(const VisualUniforms& u) {
    float sum = 0.0f, moment = 0.0f;
    for (std::size_t i = 0; i < u.spectrum.size(); ++i) {
        const float s = std::clamp(u.spectrum[i], 0.0f, 1.0f);
        sum += s;
        moment += static_cast<float>(i) * s;
    }
    if (sum < 1e-3f) return -1.0f;
    return moment / (sum * static_cast<float>(u.spectrum.size() - 1));
}

int ChladniVisual::mode_for(float centroid) {
    const int   last = static_cast<int>(ChladniPlate::modes().size()) - 1;
    const float t    = std::clamp((centroid - kCentroidLow) / (kCentroidHigh - kCentroidLow), 0.0f, 1.0f);
    return static_cast<int>(std::lround(t * static_cast<float>(last)));
}

void ChladniVisual::update(const VisualUniforms& u, float dt) {
    const int grains = grain_count(u.geometry);
    if (grains != plate_.grain_count()) plate_.set_grain_count(grains);

    // The brightness of the music, slowly, picks the next mode.
    const float c = centroid(u);
    if (c >= 0.0f) centroid_ = approach(centroid_, c, 0.5f, dt);

    // A bass hit, once a figure has had its time, glides into a new mode
    // near the one the centroid picks, never the current one.
    since_mode_ += dt;
    const bool hit = hits_.fire(u.bass_energy, kHitMargin, dt);
    if ((hit && since_mode_ >= kDwell) || since_mode_ >= kIdleChange) {
        const int last = static_cast<int>(ChladniPlate::modes().size()) - 1;
        std::uniform_int_distribution<int> jitter(-3, 3);
        int next = std::clamp(mode_for(centroid_) + jitter(rng_), 0, last);
        if (next == plate_.mode()) next = next < last ? next + 1 : next - 1;
        plate_.set_mode(next, kChladniGlide);
        since_mode_ = 0.0f;
    }

    // Loud passages and beats shake the plate harder; the highs keep even
    // the sand on the lines shimmering, and a strong beat throws it off
    // them for a moment.
    loud_ = approach(loud_, loudness(u), 2.0f, dt);
    const float beat  = std::clamp(u.beat_pulse, 0.0f, 1.0f);
    const float shake = 0.35f + 1.1f * loud_ + 0.8f * beat;
    const float floor = 0.012f + 0.05f * std::clamp(u.high_energy, 0.0f, 1.0f) + 0.12f * beat * beat;
    plate_.advance(dt * u.geometry.speed_scale(), shake, floor);

    for (float& e : lead_energy_) e = approach(e, loud_, 8.0f, dt);
}

void ChladniVisual::build(const VisualUniforms& u) {
    Mesh mesh(vertices_, batches_);

    // The plate's rim.
    mesh.begin();
    const Vec3f corners[] = {{-kPlateRim, -kPlateRim, 0.0f}, {kPlateRim, -kPlateRim, 0.0f},
                             {kPlateRim, kPlateRim, 0.0f},   {-kPlateRim, kPlateRim, 0.0f}};
    for (int k = 0; k <= 4; ++k) mesh.add(corners[k % 4], 0.0f, 0, 1.0f, 0.30f);
    mesh.end(GL_LINE_STRIP, LineMode::Guide);

    // More grains are each a little dimmer, so the lines don't burn out.
    const int   grains = plate_.grain_count();
    const float scale  = std::sqrt(10000.0f / static_cast<float>(std::max(grains, 1)));
    auto slot = [&](int i) { return std::min(kChladniSlots - 1, static_cast<int>(plate_.motion(i) * 10.0f)); };

    // Each grain's last hop, as a streak, then the grain itself.
    mesh.begin();
    for (int i = 0; i < grains; ++i) {
        const int s = slot(i);
        mesh.add({plate_.previous_x(i), plate_.previous_y(i), 0.0f}, 1.0f, s, 1.0f, 0.55f * scale);
        mesh.add({plate_.x(i), plate_.y(i), 0.0f}, 0.0f, s, 1.0f, 0.55f * scale);
    }
    mesh.end(GL_LINES, LineMode::Dust);

    mesh.begin();
    const float size = 2.4f + 0.8f * u.beat_pulse;
    for (int i = 0; i < grains; ++i) {
        // Sand on a line is brighter than sand in flight.
        const float settle = 1.0f - 0.55f * std::min(plate_.motion(i) * 4.0f, 1.0f);
        mesh.add({plate_.x(i), plate_.y(i), 0.0f}, 0.0f, slot(i), size, 1.1f * scale * settle);
    }
    mesh.end(GL_POINTS, LineMode::Dot);
}

void ChladniVisual::render(const VisualUniforms& u, LineArtRenderer& art, int width, int height) {
    update(u, frame_dt(has_time_, last_time_, u.time_seconds));
    build(u);

    LineArtFrame frame = base_frame(u);
    frame.view        = plane_view(u.rot_yaw, u.rot_pitch, kFill / kPlateReach);
    frame.palette     = visual_util::palette_for(u.geometry, kHue, kChladniHueSpread);
    frame.hue_axis    = {0.0f, 0.0f, 1.0f};
    frame.lead_count  = kChladniSlots;
    frame.lead_energy = lead_energy_;
    art.draw(vertices_, batches_, frame, width, height);
}

// --- PhyllotaxisVisual -------------------------------------------------------

namespace {

constexpr int   kSeedSlots   = 12;     // palette slots: the spirals' hues
constexpr float kSeedSpacing = 1.77f;  // mean distance between seeds (sqrt(pi)), in units of the radius scale
constexpr float kSeedGrowIn  = 12.0f;  // births over which a newborn seed grows to full size
constexpr float kSeedFadeOut = 40.0f;  // births over which the oldest seeds fade out at the rim

} // namespace

PhyllotaxisVisual::PhyllotaxisVisual()
    : system_(Phyllotaxis::kMaxSeeds) {
    vertices_.reserve(static_cast<std::size_t>(Phyllotaxis::kMaxSeeds) + 8);
}

int PhyllotaxisVisual::seed_count(const GeometryControls& controls) {
    return std::clamp(250 * lead_count(controls), 250, Phyllotaxis::kMaxSeeds);
}

void PhyllotaxisVisual::update(const VisualUniforms& u, float dt) {
    // The bass drives the growth: rising quickly, easing off slowly.
    const float target = (6.0f + 30.0f * std::clamp(u.bass_energy, 0.0f, 1.0f)) * u.geometry.speed_scale();
    growth_ = approach(growth_, target, target > growth_ ? 4.0f : 1.0f, dt);
    system_.grow(static_cast<double>(growth_ * dt));

    // The mids twist the head away from its even packing.
    mid_slow_ = approach(mid_slow_, std::clamp(u.mid_energy, 0.0f, 1.0f), 0.6f, dt);
    twist_    = kMaxTwist * mid_slow_;

    // A bass hit, once 20 s have passed, gives the newborn seeds another
    // noble angle.
    since_family_ += dt;
    const bool hit = hits_.fire(u.bass_energy, kHitMargin, dt);
    if ((hit && since_family_ >= kMinChange) || since_family_ >= kIdleChange) {
        std::uniform_int_distribution<int> pick(1, Phyllotaxis::kFamilies - 1);
        system_.set_family((system_.family() + pick(rng_)) % Phyllotaxis::kFamilies);
        since_family_ = 0.0f;
    }

    if (u.geometry.auto_rotate) spin_ = std::fmod(spin_ + dt * (0.04f + 0.08f * u.mid_energy), kTwoPi);

    const float reach = std::sqrt(static_cast<float>(seed_count(u.geometry))) + 1.0f;
    reach_ = reach_ <= 0.0f ? reach : approach(reach_, reach, 3.0f, dt);

    for (float& e : lead_energy_) e = approach(e, loudness(u), 8.0f, dt);
}

void PhyllotaxisVisual::build(const VisualUniforms& u) {
    Mesh mesh(vertices_, batches_);
    const int   seeds   = std::min(seed_count(u.geometry), system_.count());
    const float n       = static_cast<float>(seeds);
    // A seed's size on screen (px at 1080p) is about the spacing between
    // seeds: the head fills kFill of the half height.
    const float spacing = kSeedSpacing * kFill * 540.0f / std::max(reach_, 1.0f);
    // Colour by the spirals that show at mid radius.
    const float shown   = 2.2f * std::sqrt(0.5f * n);
    constexpr int bars  = static_cast<int>(audio::kSpectrumBarCount);

    mesh.begin();
    for (int rank = 0; rank < seeds; ++rank) {
        const float age = system_.age(rank);
        float       x = 0.0f, y = 0.0f;
        Phyllotaxis::position(age, system_.angle(rank), twist_, spin_, x, y);

        // The spectrum by radius: bass at the centre, highs at the rim.
        const float rho  = std::sqrt(std::clamp(age / n, 0.0f, 1.0f));
        const float bar  = rho * static_cast<float>(bars - 1);
        const int   b0   = std::min(static_cast<int>(bar), bars - 2);
        const float t    = bar - static_cast<float>(b0);
        const float s    = u.spectrum[static_cast<std::size_t>(b0)] * (1.0f - t) +
                           u.spectrum[static_cast<std::size_t>(b0 + 1)] * t;
        const float grow = std::clamp(age / kSeedGrowIn, 0.0f, 1.0f);
        const float fade = std::clamp((n - age) / kSeedFadeOut, 0.0f, 1.0f);
        const float size = spacing * (0.80f + 0.35f * s) * (1.0f + 0.12f * u.beat_pulse) * (0.3f + 0.7f * grow);
        const float glow = (0.45f + 0.9f * s) * fade;

        // Neighbouring spirals get neighbouring hues, up one side of the
        // head and back down the other, so there is no seam.
        const int   family  = system_.family_of(rank);
        const int   spirals = Phyllotaxis::spirals_near(family, shown);
        const float r       = static_cast<float>(Phyllotaxis::spiral_rank(family, spirals, system_.id(rank))) /
                              static_cast<float>(spirals);
        const float hue     = 1.0f - std::fabs(2.0f * r - 1.0f);
        mesh.add_hue({x, y, 0.0f}, 0.0f, hue * static_cast<float>(kSeedSlots - 1), size, glow);
    }
    mesh.end(GL_POINTS, LineMode::Seed);
}

void PhyllotaxisVisual::render(const VisualUniforms& u, LineArtRenderer& art, int width, int height) {
    update(u, frame_dt(has_time_, last_time_, u.time_seconds));
    build(u);

    LineArtFrame frame = base_frame(u);
    frame.view        = plane_view(u.rot_yaw, u.rot_pitch, kFill / std::max(reach_, 1.0f));
    frame.palette     = visual_util::palette_for(u.geometry, kHue, kHueSpread);
    frame.hue_axis    = {0.0f, 0.0f, 1.0f};
    frame.lead_count  = kSeedSlots;
    frame.lead_energy = lead_energy_;
    art.draw(vertices_, batches_, frame, width, height);
}

} // namespace sonividens::render

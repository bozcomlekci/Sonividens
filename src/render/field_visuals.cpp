#include "render/field_visuals.hpp"

#include "render/gl.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace sonividens::render {
namespace {

using visual_util::approach;
using visual_util::kHitMargin;
using visual_util::kIdleChange;
using visual_util::kMinChange;
using visual_util::loudness;

// --- reaction-diffusion ---

// The smoothed loudness of a quiet passage (spots), and how much louder a
// full drop is (coral).
constexpr float kQuietDrive = 0.08f;
constexpr float kDriveSpan  = 0.25f;
// Iterations per second at speed 1x and medium bass (8 a frame at 60 FPS).
constexpr float kIterationsPerSecond = 480.0f;
constexpr int   kMaxIterationsPerFrame = 40;
constexpr float kDropGap = 0.3f;  // seconds between seeds from successive hits
// The pattern grows in from a scatter of seeds: until it has had
// kGrowIterations iterations, every frame adds as many extra as fit in its
// step budget. That fills the screen in well under a second, or in a few
// seconds in an unoptimized build, without ever stalling a frame.
constexpr int  kSeeds          = 40;
constexpr int  kGrowIterations = 1600;
constexpr int  kChunk          = 4;  // iterations between clock checks
constexpr auto kStepBudget     = std::chrono::microseconds(5000);

void set_uniform(unsigned int program, const char* name, float value) {
    gl::glUniform1f(gl::glGetUniformLocation(program, name), value);
}

} // namespace

// --- ReactionDiffusionVisual -------------------------------------------------

GrayScottRates ReactionDiffusionVisual::rates_for(float drive) {
    return regime_rates((drive - kQuietDrive) / kDriveSpan);
}

ReactionDiffusionVisual::ReactionDiffusionVisual()
    : sim_(kWidth, kHeight) {
    const GrayScottRates rates = rates_for(drive_);
    sim_.set_rates(rates.feed, rates.kill);
    scatter(kSeeds);
    grow_left_ = kGrowIterations;
}

void ReactionDiffusionVisual::scatter(int count) {
    std::uniform_real_distribution<float> x(0.1f * kWidth, 0.9f * kWidth);
    std::uniform_real_distribution<float> y(0.1f * kHeight, 0.9f * kHeight);
    std::uniform_real_distribution<float> r(2.5f, 4.5f);
    for (int i = 0; i < count; ++i) {
        const float px = x(rng_);
        const float py = y(rng_);
        sim_.drop(px, py, r(rng_));
    }
}

void ReactionDiffusionVisual::update(const VisualUniforms& u, float dt) {
    const float speed = u.geometry.speed_scale();

    // The regime follows the loudness, slowly: a pattern needs seconds to
    // reshape.
    drive_ = approach(drive_, loudness(u), 0.35f, dt);
    bass_  = approach(bass_, u.bass_energy, u.bass_energy > bass_ ? 8.0f : 2.0f, dt);
    const GrayScottRates rates = rates_for(drive_);
    sim_.set_rates(rates.feed, rates.kill);

    // Bass hits seed new growth. Now and then a hit also turns the swirl
    // around and scatters a handful of seeds.
    since_drop_ += dt;
    since_change_ += dt;
    const bool hit = hits_.fire(u.bass_energy, kHitMargin, dt);
    if ((hit && since_change_ >= kMinChange) || since_change_ >= kIdleChange) {
        swirl_ = -swirl_;
        scatter(8);
        since_change_ = 0.0f;
        since_drop_   = 0.0f;
    } else if (hit && since_drop_ >= kDropGap) {
        scatter(1);
        since_drop_ = 0.0f;
    }

    // The bass speeds up the growth and the outward flow. The iterations
    // stop early if they overrun the frame's budget (a slow build); while
    // the pattern is still growing in, extra ones fill the rest of it.
    using Clock         = std::chrono::steady_clock;
    const auto deadline = Clock::now() + kStepBudget;
    owed_ += kIterationsPerSecond * (0.6f + 0.8f * bass_) * speed * dt;
    const int n = std::min(static_cast<int>(owed_), kMaxIterationsPerFrame);
    owed_       = n == kMaxIterationsPerFrame ? 0.0f : owed_ - static_cast<float>(n);
    for (int done = 0; done < n && Clock::now() < deadline; done += kChunk) {
        sim_.step(std::min(kChunk, n - done));
    }
    while (grow_left_ > 0 && Clock::now() < deadline) {
        sim_.step(kChunk);
        grow_left_ -= kChunk;
    }

    const float zoom = std::exp((0.03f + 0.15f * bass_) * speed * dt);
    const float turn = u.geometry.auto_rotate ? swirl_ * (0.03f + 0.09f * u.mid_energy) * speed * dt : 0.0f;
    sim_.advect(zoom, turn);
}

void ReactionDiffusionVisual::prepare(const VisualUniforms& u, unsigned int program) {
    update(u, visual_util::frame_dt(has_time_, last_time_, u.time_seconds));
    sim_.to_bytes(bytes_);
    texture_.upload(bytes_.data(), kWidth, kHeight, false);
    texture_.bind();

    const LinePalette palette = visual_util::palette_for(u.geometry, kHue, 0.0f);
    gl::glUniform2f(gl::glGetUniformLocation(program, "u_fieldSize"), static_cast<float>(kWidth),
                    static_cast<float>(kHeight));
    set_uniform(program, "u_paletteHue", palette.hue_base);
    set_uniform(program, "u_paletteSat", palette.saturation);
    set_uniform(program, "u_paletteRainbow", palette.rainbow ? 1.0f : 0.0f);
}

// --- SpectrumRidgelineVisual -------------------------------------------------

int SpectrumRidgelineVisual::line_count(const GeometryControls& c) {
    const int n = static_cast<int>(std::lround(static_cast<float>(kDefaultLines) * c.trail_scale()));
    return std::clamp(n, kMinLines, SpectrumHistory::kRows);
}

void SpectrumRidgelineVisual::prepare(const VisualUniforms& u, unsigned int program) {
    const float dt = visual_util::frame_dt(has_time_, last_time_, u.time_seconds);

    // The spectrum, lightly smoothed so that successive ridges flow into
    // each other.
    previous_ = smooth_;
    for (std::size_t b = 0; b < smooth_.size(); ++b) {
        const float target = u.spectrum[b];
        smooth_[b]         = approach(smooth_[b], target, target > smooth_[b] ? 30.0f : 12.0f, dt);
    }
    if (!texture_.ready()) {
        texture_.upload(history_.data(), SpectrumHistory::kColumns, SpectrumHistory::kRows, false);
    }

    // New ridges arrive at a steady rate. Several in one frame (at high
    // speed) are spread between last frame's spectrum and this one's.
    const float travel = kRowsPerSecond * u.geometry.speed_scale() * dt;
    const float jitter = 0.2f + 0.8f * u.high_energy;
    phase_ += travel;
    for (int pushes = 0; phase_ >= 1.0f; ++pushes) {
        phase_ -= 1.0f;
        if (pushes == SpectrumHistory::kRows) {
            phase_ = std::fmod(phase_, 1.0f);
            break;
        }
        const float back = std::clamp(phase_ / travel, 0.0f, 1.0f);  // how far back in this frame it belongs
        for (std::size_t b = 0; b < bins_.size(); ++b) bins_[b] = smooth_[b] + (previous_[b] - smooth_[b]) * back;
        history_.push(bins_.data(), static_cast<int>(bins_.size()), jitter);
        texture_.upload_row(history_.slot(0), history_.row(0));
    }
    texture_.bind();

    const LinePalette palette = visual_util::palette_for(u.geometry, kHue, 0.0f);
    gl::glUniform2f(gl::glGetUniformLocation(program, "u_fieldSize"), static_cast<float>(SpectrumHistory::kColumns),
                    static_cast<float>(SpectrumHistory::kRows));
    set_uniform(program, "u_head", static_cast<float>(history_.slot(0)));
    set_uniform(program, "u_lines", static_cast<float>(line_count(u.geometry)));
    set_uniform(program, "u_phase", phase_);
    set_uniform(program, "u_ridgeWidth", SpectrumHistory::kRidgeWidth);
    set_uniform(program, "u_paletteHue", palette.hue_base);
    set_uniform(program, "u_paletteSat", palette.saturation);
    set_uniform(program, "u_paletteRainbow", palette.rainbow ? 1.0f : 0.0f);
}

// --- FieldVisuals ------------------------------------------------------------

bool FieldVisuals::handles(VisualShaderId id) {
    return id == VisualShaderId::ReactionDiffusion || id == VisualShaderId::SpectrumRidgeline;
}

void FieldVisuals::prepare(VisualShaderId id, const VisualUniforms& u, unsigned int program) {
    if (id == VisualShaderId::ReactionDiffusion) {
        if (!reaction_) reaction_ = std::make_unique<ReactionDiffusionVisual>();
        reaction_->prepare(u, program);
    } else if (id == VisualShaderId::SpectrumRidgeline) {
        if (!ridgeline_) ridgeline_ = std::make_unique<SpectrumRidgelineVisual>();
        ridgeline_->prepare(u, program);
    }
}

} // namespace sonividens::render

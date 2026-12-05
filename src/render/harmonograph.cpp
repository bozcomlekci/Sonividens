#include "render/harmonograph.hpp"

#include <algorithm>
#include <cmath>

namespace sonividens::render {
namespace {

constexpr double kTwoPi = 6.283185307179586;

// p : q ratios; the rosettes have 5, 5, 7, 4, 7, 8, 9 and 8 points.
constexpr Harmonograph::Ratios kRatioSets[Harmonograph::kRatioSetCount] = {
    {2, 3}, {3, 2}, {3, 4}, {1, 3}, {2, 5}, {3, 5}, {4, 5}, {5, 3},
};

// Swing caps: both pendulums circle in the xy plane with a little z.
constexpr float kWeights[Harmonograph::kOscillators] = {1.0f, 1.0f, 0.25f, 0.6f, 0.6f, 0.35f};

} // namespace

const Harmonograph::Ratios& Harmonograph::ratio_set(int index) {
    const int n = kRatioSetCount;
    return kRatioSets[((index % n) + n) % n];
}

Harmonograph::Harmonograph(std::uint32_t seed)
    : rng_(seed) {
    std::uniform_real_distribution<float>  unit(-1.0f, 1.0f);
    std::uniform_real_distribution<float>  apart(0.3f, 1.0f);
    std::uniform_real_distribution<double> any_phase(0.0, kTwoPi);
    for (int k = 0; k < kOscillators; ++k) {
        const auto i = static_cast<std::size_t>(k);
        phase_[i]  = any_phase(rng_);
        offset_[i] = unit(rng_);
        decay_[i]  = kDecay * (1.0f + 0.2f * unit(rng_));  // pendulums damp at slightly different rates
        amp_[i]    = kStartSwing * weight(k) * kMaxSwing;
    }
    // Both pendulums circle in the xy plane, the other way round from each
    // other (y a quarter turn behind x for the rotary, ahead for the
    // lateral), so the pen draws a (p + q)-pointed rosette. A circle's x and
    // y share tuning and damping so it stays round; p and q are tuned to
    // opposite sides of the ratio, so the rosette always precesses.
    phase_[1] = std::fmod(phase_[0] + kTwoPi / 4.0, kTwoPi);
    phase_[4] = std::fmod(phase_[3] + 3.0 * kTwoPi / 4.0, kTwoPi);
    const float side = unit(rng_) < 0.0f ? -1.0f : 1.0f;
    offset_[0] = offset_[1] = side * apart(rng_);
    offset_[3] = offset_[4] = -side * apart(rng_);
    decay_[1] = decay_[0];
    decay_[4] = decay_[3];
    for (int k = 0; k < kOscillators; ++k) freq_[static_cast<std::size_t>(k)] = target_frequency(k);
    trail_.assign(kTrailCapacity, Vec3f {});
}

void Harmonograph::set_ratios(int index) {
    ratios_ = ((index % kRatioSetCount) + kRatioSetCount) % kRatioSetCount;
}

void Harmonograph::set_detune(float amount) {
    detune_ = std::clamp(amount, 0.0f, 1.0f);
}

float Harmonograph::weight(int osc) {
    return kWeights[static_cast<std::size_t>(osc)];
}

float Harmonograph::target_frequency(int osc) const {
    const Ratios& r    = ratio_set(ratios_);
    const int     mult = osc < 3 ? r.p : r.q;
    return kBaseFrequency * static_cast<float>(mult) *
           (1.0f + detune_ * kMaxDetune * offset_[static_cast<std::size_t>(osc)]);
}

void Harmonograph::drive(float target, float rate) {
    drive_target_ = std::clamp(target, 0.0f, 1.0f);
    drive_rate_   = std::max(rate, 0.0f);
}

float Harmonograph::swing() const {
    float s = 0.0f;
    for (int k = 0; k < kOscillators; ++k) s += amp_[static_cast<std::size_t>(k)] / (weight(k) * kMaxSwing);
    return s / static_cast<float>(kOscillators);
}

float Harmonograph::max_extent() {
    float extent = 0.0f;
    for (int axis = 0; axis < 3; ++axis) extent = std::max(extent, (weight(axis) + weight(axis + 3)) * kMaxSwing);
    return extent;
}

Vec3f Harmonograph::position() const {
    float c[3] = {0.0f, 0.0f, 0.0f};
    for (int k = 0; k < kOscillators; ++k) {
        const auto i = static_cast<std::size_t>(k);
        c[k % 3] += amp_[i] * static_cast<float>(std::sin(phase_[i]));
    }
    return {c[0], c[1], c[2]};
}

void Harmonograph::step(float h) {
    const float glide = 1.0f - std::exp(-kGlideRate * h);
    const float grow  = 1.0f - std::exp(-drive_rate_ * h);
    for (int k = 0; k < kOscillators; ++k) {
        const auto i = static_cast<std::size_t>(k);
        freq_[i] += (target_frequency(k) - freq_[i]) * glide;
        phase_[i] = std::fmod(phase_[i] + kTwoPi * freq_[i] * h, kTwoPi);
        float       a    = amp_[i] * std::exp(-decay_[i] * h);
        const float want = drive_target_ * weight(k) * kMaxSwing;
        if (a < want) a += (want - a) * grow;
        amp_[i] = std::clamp(a, weight(k) * kMinSwing, weight(k) * kMaxSwing);
    }
}

void Harmonograph::advance(float sim_time) {
    // Step exactly to each sample time, so samples are evenly spaced
    // whatever the frame rate.
    double remaining = std::clamp(sim_time, 0.0f, 0.5f);
    while (remaining > 1e-9) {
        const double h = std::min(remaining, static_cast<double>(kSampleSpacing) - sample_clock_);
        step(static_cast<float>(h));
        sample_clock_ += h;
        remaining     -= h;
        if (sample_clock_ >= static_cast<double>(kSampleSpacing) - 1e-9) {
            sample_clock_ = 0.0;
            push_trail(position());
        }
    }
}

void Harmonograph::push_trail(const Vec3f& p) {
    trail_[trail_head_] = p;
    trail_head_         = (trail_head_ + 1) % kTrailCapacity;
    trail_count_        = std::min<std::size_t>(trail_count_ + 1, kTrailCapacity);
}

const Vec3f& Harmonograph::trail_point(std::size_t i) const {
    const std::size_t start = trail_count_ < static_cast<std::size_t>(kTrailCapacity) ? 0 : trail_head_;
    return trail_[(start + i) % kTrailCapacity];
}

} // namespace sonividens::render

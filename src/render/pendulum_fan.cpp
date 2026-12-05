#include "render/pendulum_fan.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace sonividens::render {
namespace {

constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

float wrap_angle(float a) {
    a = std::fmod(a + kPi, kTwoPi);
    if (a < 0.0f) a += kTwoPi;
    return a - kPi;
}

PendulumState axpy(const PendulumState& s, const PendulumState& d, float h) {
    return {s.t1 + d.t1 * h, s.t2 + d.t2 * h, s.w1 + d.w1 * h, s.w2 + d.w2 * h};
}

float sign_of(float v) {
    return v >= 0.0f ? 1.0f : -1.0f;
}

} // namespace

PendulumFan::PendulumFan(float theta1, float theta2) {
    trails_.assign(static_cast<std::size_t>(kMaxPendulums) * kTrailCapacity, Vec3f {});
    release(theta1, theta2);
}

void PendulumFan::release(float theta1, float theta2) {
    states_.assign(kMaxPendulums, PendulumState {});
    for (int i = 0; i < kMaxPendulums; ++i) {
        states_[static_cast<std::size_t>(i)] = {theta1, theta2 + static_cast<float>(i) * kSpread, 0.0f, 0.0f};
    }
    trail_count_ = 0;
    trail_head_  = 0;
}

void PendulumFan::resync() {
    const PendulumState lead = states_[0];
    for (int i = 1; i < kMaxPendulums; ++i) {
        PendulumState s = lead;
        s.t2 += static_cast<float>(i) * kSpread;
        states_[static_cast<std::size_t>(i)] = s;
        std::copy_n(trails_.begin(), kTrailCapacity,
                    trails_.begin() + static_cast<std::ptrdiff_t>(i) * kTrailCapacity);
    }
}

void PendulumFan::kick(float strength) {
    strength = std::clamp(strength, 0.0f, 1.0f);
    // The same change for every pendulum, so ones still moving as one stay
    // together: a boost along pendulum 0's motion plus a push in its direction.
    const float boost = 1.0f + 0.5f * strength;
    const float push1 = 0.6f * strength * sign_of(states_[0].w1);
    const float push2 = 1.2f * strength * sign_of(states_[0].w2);
    for (PendulumState& s : states_) {
        s.w1 = s.w1 * boost + push1;
        s.w2 = s.w2 * boost + push2;
    }
}

void PendulumFan::set_thermostat(float target, float rate) {
    target_energy_ = target;
    thermostat_    = std::max(rate, 0.0f);
}

// Double pendulum with m1 = m2 = 1 and l1 = l2 = 1 (the usual Lagrangian
// equations of motion, angles measured from straight down).
PendulumState PendulumFan::derivative(const PendulumState& s) {
    constexpr float g = kGravity;
    const float d   = s.t1 - s.t2;
    const float sd  = std::sin(d);
    const float cd  = std::cos(d);
    const float den = 3.0f - std::cos(2.0f * d);
    const float a1  = (-3.0f * g * std::sin(s.t1) - g * std::sin(s.t1 - 2.0f * s.t2) -
                       2.0f * sd * (s.w2 * s.w2 + s.w1 * s.w1 * cd)) / den;
    const float a2  = (2.0f * sd * (2.0f * s.w1 * s.w1 + 2.0f * g * std::cos(s.t1) + s.w2 * s.w2 * cd)) / den;
    return {s.w1, s.w2, a1, a2};
}

PendulumState PendulumFan::rk4(const PendulumState& s, float h) {
    const PendulumState k1 = derivative(s);
    const PendulumState k2 = derivative(axpy(s, k1, 0.5f * h));
    const PendulumState k3 = derivative(axpy(s, k2, 0.5f * h));
    const PendulumState k4 = derivative(axpy(s, k3, h));
    const float         w  = h / 6.0f;
    return {s.t1 + w * (k1.t1 + 2.0f * k2.t1 + 2.0f * k3.t1 + k4.t1),
            s.t2 + w * (k1.t2 + 2.0f * k2.t2 + 2.0f * k3.t2 + k4.t2),
            s.w1 + w * (k1.w1 + 2.0f * k2.w1 + 2.0f * k3.w1 + k4.w1),
            s.w2 + w * (k1.w2 + 2.0f * k2.w2 + 2.0f * k3.w2 + k4.w2)};
}

float PendulumFan::kinetic_energy(const PendulumState& s) {
    return s.w1 * s.w1 + 0.5f * s.w2 * s.w2 + s.w1 * s.w2 * std::cos(s.t1 - s.t2);
}

float PendulumFan::energy(const PendulumState& s) {
    return kinetic_energy(s) - 2.0f * kGravity * std::cos(s.t1) - kGravity * std::cos(s.t2);
}

Vec3f PendulumFan::inner_bob(const PendulumState& s) {
    return {std::sin(s.t1), -std::cos(s.t1), 0.0f};
}

Vec3f PendulumFan::outer_bob(const PendulumState& s) {
    return {std::sin(s.t1) + std::sin(s.t2), -std::cos(s.t1) - std::cos(s.t2), 0.0f};
}

void PendulumFan::advance(float seconds) {
    clock_ += std::clamp(seconds, 0.0f, 0.1f);
    while (clock_ >= kStep) {
        clock_ -= kStep;
        for (PendulumState& s : states_) {
            s = rk4(s, kStep);
            if (std::fabs(s.t1) > kPi) s.t1 = wrap_angle(s.t1);
            if (std::fabs(s.t2) > kPi) s.t2 = wrap_angle(s.t2);
            if (thermostat_ > 0.0f) {
                // Friction (or anti-friction) in proportion to the energy
                // gap, capped at `thermostat_` per second. Scaling the speeds
                // never stops a pendulum dead, even far above the target.
                const float gap   = std::clamp((target_energy_ - energy(s)) / 10.0f, -1.0f, 1.0f);
                const float scale = 1.0f + thermostat_ * gap * kStep;
                s.w1 *= scale;
                s.w2 *= scale;
            }
        }
        if (++sample_steps_ >= kStepsPerSample) {
            sample_steps_ = 0;
            push_trail();
        }
    }
}

float PendulumFan::spread(int count) const {
    count = std::clamp(count, 1, kMaxPendulums);
    if (count < 2) return 0.0f;
    const PendulumState& lead = states_[0];
    double sum = 0.0;
    for (int i = 1; i < count; ++i) {
        const PendulumState& s  = states_[static_cast<std::size_t>(i)];
        const float          d1 = wrap_angle(s.t1 - lead.t1);
        const float          d2 = wrap_angle(s.t2 - lead.t2);
        sum += static_cast<double>(d1) * d1 + static_cast<double>(d2) * d2;
    }
    return static_cast<float>(std::sqrt(sum / (2.0 * (count - 1))));
}

void PendulumFan::push_trail() {
    for (int i = 0; i < kMaxPendulums; ++i) {
        trails_[static_cast<std::size_t>(i) * kTrailCapacity + trail_head_] = outer_bob(states_[static_cast<std::size_t>(i)]);
    }
    trail_head_  = (trail_head_ + 1) % kTrailCapacity;
    trail_count_ = std::min<std::size_t>(trail_count_ + 1, kTrailCapacity);
}

const Vec3f& PendulumFan::trail_point(int pendulum, std::size_t i) const {
    const std::size_t start = trail_count_ < static_cast<std::size_t>(kTrailCapacity) ? 0 : trail_head_;
    return trails_[static_cast<std::size_t>(pendulum) * kTrailCapacity + (start + i) % kTrailCapacity];
}

} // namespace sonividens::render

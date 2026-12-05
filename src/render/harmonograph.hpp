#pragma once

// A 3D rotary harmonograph: the pen is the sum of two damped pendulums
// circling the other way round from each other in the xy plane, one at
// frequency p and one at q, each with a little swing in z too. Each
// pendulum's x, y and z swings are one oscillator each:
//   x(t) = A_px(t) sin(phi_px(t)) + A_qx(t) sin(phi_qx(t)),
//   dphi/dt = 2*pi*f,  dA/dt = -decay * A,
// and likewise y and z. With p:q a small whole-number ratio the pen draws
// a (p + q)-pointed rosette; a small detuning makes it precess, and as the
// swings decay it spirals inward into nested curves. A drive swells the
// swings back, and a new ratio glides in, both without the pen jumping.
// Pure C++ (no GL).

#include "render/attractors.hpp"  // Vec3f

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace sonividens::render {

class Harmonograph {
public:
    static constexpr int   kOscillators   = 6;        // x, y, z of the p pendulum, then of the q one
    static constexpr int   kTrailCapacity = 32768;
    static constexpr float kSampleSpacing = 0.002f;   // time units between trail samples
    static constexpr float kBaseFrequency = 0.25f;    // cycles per time unit at ratio 1
    static constexpr float kDecay         = 0.06f;    // mean swing decay rate (1 / time unit)
    static constexpr float kMinSwing      = 0.25f;    // swings never decay below this ...
    static constexpr float kMaxSwing      = 1.0f;     // ... nor grow above this (x weight)
    static constexpr float kStartSwing    = 0.9f;     // swing at release
    static constexpr float kGlideRate     = 1.5f;     // frequencies glide to new ratios (1 / time unit)
    static constexpr float kMaxDetune     = 0.02f;    // relative frequency offset at detune 1

    // Frequency multipliers of the two pendulums.
    struct Ratios {
        int p, q;
    };
    static constexpr int kRatioSetCount = 8;
    static const Ratios& ratio_set(int index);

    explicit Harmonograph(std::uint32_t seed);

    void set_ratios(int index);      // the frequencies glide there
    int  ratios() const { return ratios_; }
    void set_detune(float amount);   // 0..1: how far the oscillators are tuned off the exact ratio
    // Swings below `target` (0..1 of the cap) grow toward it at `rate` per
    // time unit, smoothly, while every swing keeps decaying at its own rate.
    void drive(float target, float rate);
    void advance(float sim_time);

    Vec3f pen() const { return position(); }
    float swing() const;                       // mean swing relative to the cap, 0..1
    float amplitude(int osc) const { return amp_[static_cast<std::size_t>(osc)]; }
    float frequency(int osc) const { return freq_[static_cast<std::size_t>(osc)]; }
    float target_frequency(int osc) const;
    static float weight(int osc);              // swing cap of an oscillator
    // No coordinate can exceed this: the largest sum of one axis's caps.
    static float max_extent();

    std::size_t  trail_size() const { return trail_count_; }
    const Vec3f& trail_point(std::size_t i) const;  // 0 = oldest

private:
    Vec3f position() const;
    void  step(float h);
    void  push_trail(const Vec3f& p);

    std::mt19937 rng_;
    int          ratios_       = 0;
    float        detune_       = 0.5f;
    float        drive_target_ = 0.0f;
    float        drive_rate_   = 0.0f;

    std::array<double, kOscillators> phase_ {};
    std::array<float, kOscillators>  freq_ {};
    std::array<float, kOscillators>  amp_ {};
    std::array<float, kOscillators>  decay_ {};
    std::array<float, kOscillators>  offset_ {};  // -1..1, scaled by the detune

    double             sample_clock_ = 0.0;  // time since the last trail sample
    std::vector<Vec3f> trail_;
    std::size_t        trail_head_  = 0;
    std::size_t        trail_count_ = 0;
};

} // namespace sonividens::render

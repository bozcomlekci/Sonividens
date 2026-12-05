#pragma once

// A fan of double pendulums released from almost the same start. They move
// as one at first, then chaos peels them apart. Kicks add energy, a
// thermostat eases the energy toward a target (the visual sets it from the
// loudness), and resync() gathers them all back onto one pendulum.
// Arms of length 1, bobs of mass 1, pivot at the origin, y up.
// Pure C++ (no GL), so it builds and tests on any platform.

#include "render/attractors.hpp"  // Vec3f

#include <cstddef>
#include <vector>

namespace sonividens::render {

struct PendulumState {
    float t1 = 0.0f;  // inner arm angle from straight down (rad)
    float t2 = 0.0f;  // outer arm angle from straight down (rad)
    float w1 = 0.0f;  // angular velocities (rad/s)
    float w2 = 0.0f;
};

class PendulumFan {
public:
    static constexpr int   kMaxPendulums   = 48;
    static constexpr int   kTrailCapacity  = 1024;          // outer-bob samples per pendulum
    static constexpr float kStep           = 1.0f / 480.0f; // RK4 step (s)
    static constexpr int   kStepsPerSample = 2;             // trail sample every 2 steps (240 Hz)
    static constexpr float kGravity        = 9.81f;
    static constexpr float kSpread         = 1e-4f;         // start offset between neighbours (rad)

    PendulumFan(float theta1, float theta2);

    // Every pendulum starts at rest at (theta1, theta2 + i * kSpread).
    void release(float theta1, float theta2);
    // Every pendulum takes pendulum 0's state, again offset by i * kSpread,
    // and its trail history too, so no trail jumps across the screen.
    void resync();
    // Speeds every pendulum up along its current motion (0..1).
    void kick(float strength);
    // Eases each pendulum's energy toward `target`: its speeds shrink or
    // grow by up to `rate` per second, in proportion to the gap; 0 = off.
    void set_thermostat(float target, float rate);
    void advance(float seconds);

    static PendulumState derivative(const PendulumState& s);
    static PendulumState rk4(const PendulumState& s, float h);
    static float         energy(const PendulumState& s);
    static float         kinetic_energy(const PendulumState& s);
    static Vec3f         inner_bob(const PendulumState& s);
    static Vec3f         outer_bob(const PendulumState& s);

    const PendulumState& state(int i) const { return states_[static_cast<std::size_t>(i)]; }
    // RMS angle between the first `count` pendulums and pendulum 0 (rad).
    float spread(int count) const;

    std::size_t  trail_size() const { return trail_count_; }
    const Vec3f& trail_point(int pendulum, std::size_t i) const;  // 0 = oldest

private:
    void push_trail();

    std::vector<PendulumState> states_;
    float                      target_energy_ = 0.0f;
    float                      thermostat_    = 0.0f;
    float                      clock_         = 0.0f;  // time not yet integrated
    int                        sample_steps_  = 0;

    std::vector<Vec3f> trails_;  // trails_[pendulum * kTrailCapacity + slot]
    std::size_t        trail_head_  = 0;
    std::size_t        trail_count_ = 0;
};

} // namespace sonividens::render

#pragma once

// Strange-attractor simulation shared by the attractor visuals. Pure C++
// (no GL, no Win32), so it builds and tests on any platform.
//
// Each attractor is described by an AttractorSpec: its equations, the one
// parameter the music modulates (kept inside a band where the flow is
// chaotic -- see sonividens_attractor_test), and how it should be framed.
// AttractorSystem integrates a set of "lead" points that leave long trails,
// a cloud of dust particles that fills in the attractor, and sparks that
// fire when a lead crosses the spec's boundary plane.

#include <array>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace sonividens::render {

struct Vec3f {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

enum class AttractorKind {
    Halvorsen,
    Lorenz,
    Aizawa,
    Thomas,
    Dadras,
};

inline constexpr int kAttractorKindCount = 5;

struct AttractorSpec {
    AttractorKind kind;
    const char*   name;          // e.g. "halvorsen"
    const char*   param_name;    // the modulated parameter, e.g. "a"

    // The modulated parameter. Every value in [param_min, param_max] must be
    // chaotic; mids sweep it from param_quiet (silence) to param_busy.
    float param_default;
    float param_min;
    float param_max;
    float param_quiet;
    float param_busy;

    Vec3f seed;           // a point in the basin of attraction
    float seed_jitter;    // per-axis random offset around `seed`
    float settle_time;    // attractor time to discard while leaving `seed`
    float step;           // RK4 step, attractor time units
    float trail_spacing;  // attractor time between trail samples
    float trail_time;     // attractor time the drawn trails cover by default

    // Integration speed in attractor time units per wall-clock second.
    float base_speed;
    float bass_speed;     // added at full bass energy
    float onset_speed;    // added at full onset strength

    float escape_limit;   // |coordinate| beyond this => re-seed the point

    Vec3f up_axis;          // the view spins around this axis
    float view_tilt;        // default tilt of the up axis toward the viewer (rad)
    Vec3f boundary_normal;  // sparks fire when a lead crosses this plane
    bool  spark_both_ways;  // spark on crossings in both directions

    float hue;              // native palette hue (0..1)

    Vec3f (*derivative)(const Vec3f& p, float param);
};

const AttractorSpec& attractor_spec(AttractorKind kind);

struct AttractorSpark {
    Vec3f position {};
    int   lead     = 0;
    float age      = 0.0f;  // wall-clock seconds since emission
    float strength = 1.0f;  // 0..1, from the audio at emission time
};

class AttractorSystem {
public:
    static constexpr int   kMaxLeads      = 12;
    static constexpr int   kTrailCapacity = 10000;  // samples kept per lead
    static constexpr int   kDustCount     = 4000;
    static constexpr int   kDustHistory   = 6;      // positions kept per dust particle
    static constexpr int   kMaxSparks     = 96;
    static constexpr float kSparkLifetime = 0.9f;   // seconds

    explicit AttractorSystem(const AttractorSpec& spec, std::uint32_t seed = 0x5a17u);

    // Re-seeds every point and pre-integrates so that trails start full and
    // every particle already lies on the attractor.
    void reset(std::uint32_t seed);

    // Advances by `sim_time` attractor time units while `wall_dt` seconds
    // pass for spark ageing. Only the first `active_leads` leads emit sparks;
    // all kMaxLeads are always integrated so that raising the lead count
    // shows full trails at once.
    void advance(float sim_time, float wall_dt, float spark_strength, int active_leads);

    void  set_param(float value);
    float param() const { return param_; }

    const AttractorSpec& spec() const { return *spec_; }

    static Vec3f rk4_step(const AttractorSpec& spec, const Vec3f& p, float param, float h);

    const Vec3f& lead(int i) const { return leads_[static_cast<std::size_t>(i)]; }

    // Trail sample `i` of `lead`, 0 = oldest, trail_size()-1 = newest.
    std::size_t  trail_size() const { return trail_count_; }
    const Vec3f& trail_point(int lead, std::size_t i) const;

    // Dust history sample `h` (0 = newest) of particle `p`.
    const Vec3f& dust_point(int p, int h) const;

    const std::vector<AttractorSpark>& sparks() const { return sparks_; }

    // Smoothed framing: centre of the attractor and a radius enclosing it.
    Vec3f center() const { return center_; }
    float radius() const { return radius_; }

    // Points re-seeded because they escaped (diagnostics / tests).
    std::uint64_t respawn_count() const { return respawns_; }

private:
    void  integrate_leads(float sim_time, bool emit_sparks, float spark_strength, int active_leads);
    void  integrate_dust(float sim_time);
    void  push_trail_sample();
    void  update_framing(float blend);
    Vec3f respawn_near_lead(int salt);
    bool  escaped(const Vec3f& p) const;
    float boundary_coord(const Vec3f& p) const;

    const AttractorSpec* spec_;
    float                param_ = 0.0f;
    std::vector<float>   framing_dist_;  // scratch for update_framing
    std::mt19937         rng_;

    std::array<Vec3f, kMaxLeads> leads_ {};
    std::array<float, kMaxLeads> lead_side_ {};  // last sign of the boundary test
    float                        trail_clock_   = 0.0f;
    float                        boundary_mean_ = 0.0f;

    // Ring buffers: trails_[lead * kTrailCapacity + slot].
    std::vector<Vec3f> trails_;
    std::size_t        trail_head_  = 0;  // next slot to write
    std::size_t        trail_count_ = 0;

    // dust_[particle * kDustHistory + h], h = 0 newest.
    std::vector<Vec3f> dust_;

    std::vector<AttractorSpark> sparks_;

    Vec3f         center_ {};
    float         radius_   = 1.0f;
    std::uint64_t respawns_ = 0;
};

} // namespace sonividens::render

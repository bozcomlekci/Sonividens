#include "render/attractors.hpp"

#include <algorithm>
#include <cmath>

namespace sonividens::render {
namespace {

Vec3f add_scaled(const Vec3f& p, const Vec3f& d, float s) {
    return {p.x + d.x * s, p.y + d.y * s, p.z + d.z * s};
}

Vec3f normalized(const Vec3f& v) {
    const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!(len > 0.0f)) return {0.0f, 1.0f, 0.0f};
    return {v.x / len, v.y / len, v.z / len};
}

// --- Halvorsen -------------------------------------------------------------
//   dx/dt = -a*x - 4*y - 4*z - y^2   (and cyclic permutations)
// Chaotic for a in ~[1.25, 1.6]; for a >= ~1.65 (including the often quoted
// 1.89) the flow settles onto a single periodic loop, and below ~1.2 it
// escapes to infinity.
Vec3f halvorsen(const Vec3f& p, float a) {
    return {
        -a * p.x - 4.0f * p.y - 4.0f * p.z - p.y * p.y,
        -a * p.y - 4.0f * p.z - 4.0f * p.x - p.z * p.z,
        -a * p.z - 4.0f * p.x - 4.0f * p.y - p.x * p.x,
    };
}

const AttractorSpec kSpecs[kAttractorKindCount] = {
    {
        /*kind*/ AttractorKind::Halvorsen, /*name*/ "halvorsen", /*param_name*/ "a",
        /*param_default*/ 1.40f, /*min*/ 1.30f, /*max*/ 1.55f,
        /*quiet*/ 1.55f, /*busy*/ 1.30f,
        /*seed*/ {-5.0f, 0.0f, 0.0f}, /*seed_jitter*/ 0.5f, /*settle_time*/ 40.0f,
        /*step*/ 0.004f, /*trail_spacing*/ 0.01f,
        /*base_speed*/ 0.55f, /*bass_speed*/ 1.9f, /*onset_speed*/ 0.8f,
        /*escape_limit*/ 40.0f,
        /*up_axis*/ {1.0f, 1.0f, 1.0f}, /*view_tilt*/ 0.85f,
        /*boundary_normal*/ {1.0f, 1.0f, 1.0f}, /*spark_both_ways*/ false,
        /*hue*/ 0.655f,
        /*derivative*/ &halvorsen,
    },
};

} // namespace

const AttractorSpec& attractor_spec(AttractorKind kind) {
    const int i = std::clamp(static_cast<int>(kind), 0, kAttractorKindCount - 1);
    return kSpecs[i];
}

AttractorSystem::AttractorSystem(const AttractorSpec& spec, std::uint32_t seed)
    : spec_(&spec) {
    reset(seed);
}

Vec3f AttractorSystem::rk4_step(const AttractorSpec& spec, const Vec3f& p, float param, float h) {
    const Vec3f k1 = spec.derivative(p, param);
    const Vec3f k2 = spec.derivative(add_scaled(p, k1, h * 0.5f), param);
    const Vec3f k3 = spec.derivative(add_scaled(p, k2, h * 0.5f), param);
    const Vec3f k4 = spec.derivative(add_scaled(p, k3, h), param);
    const float s  = h / 6.0f;
    return {
        p.x + s * (k1.x + 2.0f * k2.x + 2.0f * k3.x + k4.x),
        p.y + s * (k1.y + 2.0f * k2.y + 2.0f * k3.y + k4.y),
        p.z + s * (k1.z + 2.0f * k2.z + 2.0f * k3.z + k4.z),
    };
}

bool AttractorSystem::escaped(const Vec3f& p) const {
    if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return true;
    const float lim = spec_->escape_limit;
    return std::fabs(p.x) > lim || std::fabs(p.y) > lim || std::fabs(p.z) > lim;
}

float AttractorSystem::boundary_coord(const Vec3f& p) const {
    const Vec3f n = normalized(spec_->boundary_normal);
    return p.x * n.x + p.y * n.y + p.z * n.z;
}

void AttractorSystem::set_param(float value) {
    param_ = std::clamp(value, spec_->param_min, spec_->param_max);
}

void AttractorSystem::reset(std::uint32_t seed) {
    rng_.seed(seed);
    param_       = spec_->param_default;
    trail_head_  = 0;
    trail_count_ = 0;
    trail_clock_ = 0.0f;
    respawns_    = 0;
    sparks_.clear();
    sparks_.reserve(kMaxSparks);
    trails_.assign(static_cast<std::size_t>(kMaxLeads) * kTrailCapacity, Vec3f {});
    dust_.assign(static_cast<std::size_t>(kDustCount) * kDustHistory, Vec3f {});

    std::uniform_real_distribution<float> jitter(-spec_->seed_jitter, spec_->seed_jitter);
    for (auto& p : leads_) {
        p = {spec_->seed.x + jitter(rng_), spec_->seed.y + jitter(rng_), spec_->seed.z + jitter(rng_)};
    }

    // Settle onto the attractor, then fill the trails completely so the very
    // first rendered frame already shows the whole shape.
    integrate_leads(spec_->settle_time, /*emit_sparks=*/false, 0.0f, 0);
    {
        float mean = 0.0f;
        for (const auto& p : leads_) mean += boundary_coord(p);
        boundary_mean_ = mean / kMaxLeads;
    }
    trail_clock_ = 0.0f;
    integrate_leads(static_cast<float>(kTrailCapacity + 1) * spec_->trail_spacing, false, 0.0f, 0);
    for (int i = 0; i < kMaxLeads; ++i) {
        lead_side_[i] = boundary_coord(leads_[i]) >= boundary_mean_ ? 1.0f : -1.0f;
    }

    // Dust starts on random trail samples -- 12 leads x 10000 samples cover
    // the attractor well -- then integrates briefly to leave the trail lines.
    std::uniform_int_distribution<int>         pick_lead(0, kMaxLeads - 1);
    std::uniform_int_distribution<std::size_t> pick_slot(0, trail_count_ - 1);
    const float                                j = spec_->escape_limit * 1e-4f;
    std::uniform_real_distribution<float>      tiny(-j, j);
    for (int p = 0; p < kDustCount; ++p) {
        const Vec3f& base = trail_point(pick_lead(rng_), pick_slot(rng_));
        const Vec3f  q {base.x + tiny(rng_), base.y + tiny(rng_), base.z + tiny(rng_)};
        for (int h = 0; h < kDustHistory; ++h) dust_[static_cast<std::size_t>(p) * kDustHistory + h] = q;
    }
    integrate_dust(spec_->trail_spacing * 50.0f);
    for (int p = 0; p < kDustCount; ++p) {
        Vec3f* hist = &dust_[static_cast<std::size_t>(p) * kDustHistory];
        for (int h = 1; h < kDustHistory; ++h) hist[h] = hist[0];
    }

    update_framing(1.0f);
}

void AttractorSystem::advance(float sim_time, float wall_dt, float spark_strength, int active_leads) {
    // Cap the work per call (a stalled frame must not trigger a huge catch-up).
    sim_time       = std::clamp(sim_time, 0.0f, spec_->step * 400.0f);
    wall_dt        = std::max(wall_dt, 0.0f);
    spark_strength = std::clamp(spark_strength, 0.0f, 1.0f);
    active_leads   = std::clamp(active_leads, 0, kMaxLeads);

    for (auto& s : sparks_) s.age += wall_dt;
    sparks_.erase(std::remove_if(sparks_.begin(), sparks_.end(),
                                 [](const AttractorSpark& s) { return s.age >= kSparkLifetime; }),
                  sparks_.end());

    integrate_leads(sim_time, /*emit_sparks=*/true, spark_strength, active_leads);
    integrate_dust(sim_time);
    update_framing(1.0f - std::exp(-wall_dt * 2.0f));
}

const Vec3f& AttractorSystem::trail_point(int lead, std::size_t i) const {
    // Once the ring is full the oldest sample sits at trail_head_.
    const std::size_t start = trail_count_ < static_cast<std::size_t>(kTrailCapacity) ? 0 : trail_head_;
    const std::size_t slot  = (start + i) % kTrailCapacity;
    return trails_[static_cast<std::size_t>(lead) * kTrailCapacity + slot];
}

const Vec3f& AttractorSystem::dust_point(int p, int h) const {
    return dust_[static_cast<std::size_t>(p) * kDustHistory + h];
}

void AttractorSystem::push_trail_sample() {
    for (int i = 0; i < kMaxLeads; ++i) {
        trails_[static_cast<std::size_t>(i) * kTrailCapacity + trail_head_] = leads_[i];
    }
    trail_head_  = (trail_head_ + 1) % kTrailCapacity;
    trail_count_ = std::min<std::size_t>(trail_count_ + 1, kTrailCapacity);
}

Vec3f AttractorSystem::respawn_near_lead(int salt) {
    ++respawns_;
    const float j = spec_->escape_limit * 1e-3f;
    std::uniform_real_distribution<float> tiny(-j, j);
    const Vec3f& base = leads_[static_cast<std::size_t>(salt) % kMaxLeads];
    Vec3f p {base.x + tiny(rng_), base.y + tiny(rng_), base.z + tiny(rng_)};
    if (escaped(p)) p = {spec_->seed.x + tiny(rng_), spec_->seed.y + tiny(rng_), spec_->seed.z + tiny(rng_)};
    return p;
}

void AttractorSystem::integrate_leads(float sim_time, bool emit_sparks, float spark_strength,
                                      int active_leads) {
    if (!(sim_time > 0.0f)) return;
    const int   n = std::max(1, static_cast<int>(std::ceil(sim_time / spec_->step)));
    const float h = sim_time / static_cast<float>(n);

    for (int step = 0; step < n; ++step) {
        for (int i = 0; i < kMaxLeads; ++i) {
            Vec3f next = rk4_step(*spec_, leads_[i], param_, h);
            if (escaped(next)) next = respawn_near_lead(i + 1);
            leads_[i] = next;

            const float s    = boundary_coord(next);
            const float side = s >= boundary_mean_ ? 1.0f : -1.0f;
            const bool  crossed = side != lead_side_[i] && (side > 0.0f || spec_->spark_both_ways);
            if (emit_sparks && i < active_leads && crossed) {
                if (static_cast<int>(sparks_.size()) >= kMaxSparks) sparks_.erase(sparks_.begin());
                sparks_.push_back({next, i, 0.0f, spark_strength});
            }
            lead_side_[i] = side;
            // A slow running mean keeps the boundary centred as the parameter drifts.
            boundary_mean_ += (s - boundary_mean_) * (h * 0.05f / kMaxLeads);
        }

        trail_clock_ += h;
        while (trail_clock_ >= spec_->trail_spacing) {
            trail_clock_ -= spec_->trail_spacing;
            push_trail_sample();
        }
    }
}

void AttractorSystem::integrate_dust(float sim_time) {
    // One history slot per call.
    for (int p = 0; p < kDustCount; ++p) {
        Vec3f* hist = &dust_[static_cast<std::size_t>(p) * kDustHistory];
        for (int h = kDustHistory - 1; h > 0; --h) hist[h] = hist[h - 1];
    }
    if (!(sim_time > 0.0f)) return;
    const int   n = std::max(1, static_cast<int>(std::ceil(sim_time / spec_->step)));
    const float h = sim_time / static_cast<float>(n);

    for (int p = 0; p < kDustCount; ++p) {
        Vec3f* hist = &dust_[static_cast<std::size_t>(p) * kDustHistory];
        Vec3f  q    = hist[0];
        for (int step = 0; step < n; ++step) q = rk4_step(*spec_, q, param_, h);
        if (escaped(q)) {
            q = respawn_near_lead(p);
            for (int k = 1; k < kDustHistory; ++k) hist[k] = q;  // no streak across the jump
        }
        hist[0] = q;
    }
}

void AttractorSystem::update_framing(float blend) {
    double sx = 0.0, sy = 0.0, sz = 0.0;
    for (int p = 0; p < kDustCount; ++p) {
        const Vec3f& q = dust_point(p, 0);
        sx += q.x; sy += q.y; sz += q.z;
    }
    const double inv = 1.0 / kDustCount;
    const Vec3f  c {static_cast<float>(sx * inv), static_cast<float>(sy * inv), static_cast<float>(sz * inv)};

    // Mean + 2 sigma of the distance from the centre: robust to stragglers.
    double d_sum = 0.0, d_sq = 0.0;
    for (int p = 0; p < kDustCount; ++p) {
        const Vec3f& q  = dust_point(p, 0);
        const double dx = q.x - c.x, dy = q.y - c.y, dz = q.z - c.z;
        const double d  = std::sqrt(dx * dx + dy * dy + dz * dz);
        d_sum += d;
        d_sq  += d * d;
    }
    const double mean = d_sum * inv;
    const double var  = std::max(0.0, d_sq * inv - mean * mean);
    const float  r    = static_cast<float>(mean + 2.0 * std::sqrt(var));

    blend = std::clamp(blend, 0.0f, 1.0f);
    center_.x += (c.x - center_.x) * blend;
    center_.y += (c.y - center_.y) * blend;
    center_.z += (c.z - center_.z) * blend;
    radius_   += (std::max(r, 1e-3f) - radius_) * blend;
}

} // namespace sonividens::render

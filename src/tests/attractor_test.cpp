// src/tests/attractor_test.cpp
// Offline checks for the strange-attractor engine (portable, no GL). Every
// attractor kind runs through the same checks; the per-kind expectations
// live in kExpect below.
#include "render/attractors.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <tuple>

using sonividens::render::attractor_spec;
using sonividens::render::AttractorKind;
using sonividens::render::AttractorSpec;
using sonividens::render::AttractorSystem;
using sonividens::render::kAttractorKindCount;
using sonividens::render::Vec3f;

namespace {

int failures = 0;

void check(bool ok, const char* kind, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL [%s]: %s\n", kind, what);
        ++failures;
    }
}

bool near(float a, float b, float eps) { return std::fabs(a - b) <= eps; }

bool finite_and_bounded(const Vec3f& p, float limit) {
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
           std::fabs(p.x) < limit && std::fabs(p.y) < limit && std::fabs(p.z) < limit;
}

float dist1(const Vec3f& a, const Vec3f& b) {
    return std::fabs(a.x - b.x) + std::fabs(a.y - b.y) + std::fabs(a.z - b.z);
}

// Smallest largest-Lyapunov exponent we accept anywhere in a kind's
// parameter band. A periodic orbit measures ~0 (within +-0.03 here).
struct Expectation {
    AttractorKind kind;
    double        min_lyapunov;
};
const Expectation kExpect[] = {
    {AttractorKind::Halvorsen, 0.10},
};

double min_lyapunov_for(AttractorKind kind) {
    for (const auto& e : kExpect) {
        if (e.kind == kind) return e.min_lyapunov;
    }
    return 1e9;  // unknown kind: force a failure so new kinds get an entry
}

// Largest Lyapunov exponent by two-trajectory renormalisation.
double lyapunov(const AttractorSpec& spec, float param) {
    const float h = spec.step;
    Vec3f p = spec.seed;
    const int settle = static_cast<int>(spec.settle_time / h);
    for (int i = 0; i < settle; ++i) p = AttractorSystem::rk4_step(spec, p, param, h);
    const double d0 = spec.escape_limit * 2.5e-6;
    Vec3f  q {p.x + static_cast<float>(d0), p.y, p.z};
    double sum = 0.0;
    const int blocks = 400, per_block = 250;
    for (int k = 0; k < blocks; ++k) {
        for (int i = 0; i < per_block; ++i) {
            p = AttractorSystem::rk4_step(spec, p, param, h);
            q = AttractorSystem::rk4_step(spec, q, param, h);
        }
        const double dx = q.x - p.x, dy = q.y - p.y, dz = q.z - p.z;
        const double d  = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (!(d > 0.0) || !std::isfinite(d)) return -1.0;
        sum += std::log(d / d0);
        q = {static_cast<float>(p.x + dx / d * d0), static_cast<float>(p.y + dy / d * d0),
             static_cast<float>(p.z + dz / d * d0)};
    }
    return sum / (static_cast<double>(blocks) * per_block * h);
}

void test_spec_is_consistent(const AttractorSpec& s) {
    check(s.param_min < s.param_max, s.name, "param band is non-empty");
    for (float v : {s.param_default, s.param_quiet, s.param_busy}) {
        check(v >= s.param_min && v <= s.param_max, s.name, "default/quiet/busy lie inside the band");
    }
    check(s.step > 0.0f && s.trail_spacing >= s.step, s.name, "trail spacing >= RK4 step");
    check(s.base_speed > 0.0f, s.name, "positive base speed");
    check(s.hue >= 0.0f && s.hue <= 1.0f, s.name, "hue in [0,1]");
}

void test_rk4_converges(const AttractorSpec& s) {
    const Vec3f p0 = s.seed;
    auto run = [&](float h, int n) {
        Vec3f p = p0;
        for (int i = 0; i < n; ++i) p = AttractorSystem::rk4_step(s, p, s.param_default, h);
        return p;
    };
    // Measured at 5x the production step: at the step itself the truncation
    // error is already below float round-off, which would mask the order.
    const float h = s.step * 5.0f;
    const Vec3f a = run(h, 40);
    const Vec3f b = run(h * 0.5f, 80);
    const Vec3f c = run(h * 0.25f, 160);
    const float ratio = dist1(a, b) / std::max(dist1(b, c), 1e-12f);
    std::printf("  %-10s RK4 error ratio per halving: %.1f (4th order => 16)\n", s.name, ratio);
    check(ratio > 8.0f, s.name, "RK4 error shrinks ~16x per step halving");
}

void test_band_is_chaotic(const AttractorSpec& s) {
    // Guards against a parameter inside a periodic window, where every lead
    // and all the dust collapse onto one closed loop.
    const float mid = 0.5f * (s.param_min + s.param_max);
    std::set<float> params {s.param_min, s.param_max, s.param_default, s.param_quiet, s.param_busy, mid,
                            s.param_min + 0.25f * (s.param_max - s.param_min),
                            s.param_min + 0.75f * (s.param_max - s.param_min)};
    const double need = min_lyapunov_for(s.kind);
    for (float v : params) {
        const double l = lyapunov(s, v);
        std::printf("  %-10s lyapunov(%s=%.4f) = %.3f\n", s.name, s.param_name, v, l);
        check(l > need, s.name, "largest Lyapunov exponent is positive across the parameter band");
    }
}

void test_reset(const AttractorSpec& s) {
    AttractorSystem sys(s, 42);
    check(sys.trail_size() == static_cast<std::size_t>(AttractorSystem::kTrailCapacity), s.name,
          "trails are full after reset");
    for (int l = 0; l < AttractorSystem::kMaxLeads; ++l) {
        check(finite_and_bounded(sys.trail_point(l, 0), s.escape_limit), s.name, "oldest trail sample bounded");
        const Vec3f& newest = sys.trail_point(l, sys.trail_size() - 1);
        check(finite_and_bounded(newest, s.escape_limit), s.name, "newest trail sample bounded");
        check(dist1(newest, sys.lead(l)) < sys.radius() * 0.25f, s.name,
              "newest trail sample sits right behind its lead");
    }
    check(sys.radius() > 0.0f && sys.radius() < s.escape_limit * 2.0f, s.name, "framing radius plausible");
    check(sys.respawn_count() == 0, s.name, "no point escaped during warm-up");
}

void test_long_run(const AttractorSpec& s) {
    AttractorSystem sys(s, 7);
    int  sparks_seen = 0;
    bool only_active = true;
    const int frames = 60 * 40;
    const int active = 5;
    const float per_frame = s.base_speed / 60.0f * 2.0f;
    for (int f = 0; f < frames; ++f) {
        // Sweep the parameter across its whole band, as the mids would.
        const float t = static_cast<float>(f) / frames;
        sys.set_param(s.param_min + (s.param_max - s.param_min) * t);
        sys.advance(per_frame, 1.0f / 60.0f, 0.8f, active);
        sparks_seen += static_cast<int>(sys.sparks().size());
        for (const auto& sp : sys.sparks()) only_active = only_active && sp.lead < active;
    }
    for (int l = 0; l < AttractorSystem::kMaxLeads; ++l) {
        check(finite_and_bounded(sys.lead(l), s.escape_limit), s.name, "lead bounded after long run");
    }
    for (int p = 0; p < AttractorSystem::kDustCount; p += 37) {
        check(finite_and_bounded(sys.dust_point(p, 0), s.escape_limit), s.name, "dust bounded after long run");
    }
    check(sparks_seen > 0, s.name, "boundary crossings emit sparks");
    check(only_active, s.name, "only active leads emit sparks");
    check(static_cast<int>(sys.sparks().size()) <= AttractorSystem::kMaxSparks, s.name, "spark cap respected");
    for (const auto& sp : sys.sparks()) {
        check(sp.age < AttractorSystem::kSparkLifetime, s.name, "expired sparks are removed");
        check(near(sp.strength, 0.8f, 1e-6f), s.name, "spark strength is stamped from the audio");
    }
    std::printf("  %-10s respawns over long run: %llu\n", s.name,
                static_cast<unsigned long long>(sys.respawn_count()));
    check(sys.respawn_count() < 20, s.name, "points essentially never escape inside the band");
}

void test_points_spread(const AttractorSpec& s) {
    AttractorSystem sys(s, 3);
    for (int i = 0; i < 300; ++i) sys.advance(s.base_speed / 60.0f * 2.0f, 1.0f / 60.0f, 0.5f, 12);

    float min_gap = 1e30f;
    for (int i = 0; i < AttractorSystem::kMaxLeads; ++i)
        for (int j = i + 1; j < AttractorSystem::kMaxLeads; ++j)
            min_gap = std::min(min_gap, dist1(sys.lead(i), sys.lead(j)));
    check(min_gap > sys.radius() * 1e-3f, s.name, "leads do not synchronise onto one trajectory");

    // Dust should cover the attractor: count occupied cells of a 12^3 grid
    // spanning the dust's bounding box.
    Vec3f lo {1e30f, 1e30f, 1e30f}, hi {-1e30f, -1e30f, -1e30f};
    for (int p = 0; p < AttractorSystem::kDustCount; ++p) {
        const Vec3f& q = sys.dust_point(p, 0);
        lo = {std::min(lo.x, q.x), std::min(lo.y, q.y), std::min(lo.z, q.z)};
        hi = {std::max(hi.x, q.x), std::max(hi.y, q.y), std::max(hi.z, q.z)};
    }
    constexpr int G = 12;
    std::set<std::tuple<int, int, int>> cells;
    auto cell = [](float v, float a, float b) {
        return std::clamp(static_cast<int>((v - a) / std::max(b - a, 1e-6f) * G), 0, G - 1);
    };
    for (int p = 0; p < AttractorSystem::kDustCount; ++p) {
        const Vec3f& q = sys.dust_point(p, 0);
        cells.insert({cell(q.x, lo.x, hi.x), cell(q.y, lo.y, hi.y), cell(q.z, lo.z, hi.z)});
    }
    std::printf("  %-10s dust occupies %zu of %d grid cells\n", s.name, cells.size(), G * G * G);
    check(cells.size() > 200, s.name, "dust spreads over the attractor instead of a single loop");
}

void test_determinism_and_controls(const AttractorSpec& s) {
    AttractorSystem a(s, 123), b(s, 123);
    for (int i = 0; i < 120; ++i) {
        a.advance(s.base_speed / 60.0f, 1.0f / 60.0f, 0.5f, 5);
        b.advance(s.base_speed / 60.0f, 1.0f / 60.0f, 0.5f, 5);
    }
    for (int l = 0; l < AttractorSystem::kMaxLeads; ++l) {
        check(a.lead(l).x == b.lead(l).x && a.lead(l).y == b.lead(l).y && a.lead(l).z == b.lead(l).z, s.name,
              "same seed => same trajectory");
    }

    const Vec3f before = a.lead(0);
    a.advance(0.0f, 1.0f / 60.0f, 1.0f, 5);
    check(before.x == a.lead(0).x && before.y == a.lead(0).y, s.name, "zero time leaves leads in place");

    a.set_param(s.param_max + 100.0f);
    check(a.param() == s.param_max, s.name, "parameter clamped high");
    a.set_param(s.param_min - 100.0f);
    check(a.param() == s.param_min, s.name, "parameter clamped low");
}

void test_halvorsen_equations() {
    const AttractorSpec& s = attractor_spec(AttractorKind::Halvorsen);
    const Vec3f p {1.0f, -2.0f, 0.5f};
    const float a = 1.4f;
    const Vec3f d = s.derivative(p, a);
    check(near(d.x, -a * 1.0f - 4.0f * -2.0f - 4.0f * 0.5f - 4.0f, 1e-5f), s.name, "dx/dt");
    check(near(d.y, -a * -2.0f - 4.0f * 0.5f - 4.0f * 1.0f - 0.25f, 1e-5f), s.name, "dy/dt");
    check(near(d.z, -a * 0.5f - 4.0f * 1.0f - 4.0f * -2.0f - 1.0f, 1e-5f), s.name, "dz/dt");
}

} // namespace

int main() {
    test_halvorsen_equations();
    for (int k = 0; k < kAttractorKindCount; ++k) {
        const AttractorSpec& s = attractor_spec(static_cast<AttractorKind>(k));
        std::printf("[%s]\n", s.name);
        check(static_cast<int>(s.kind) == k, s.name, "spec table is in enum order");
        test_spec_is_consistent(s);
        test_rk4_converges(s);
        test_band_is_chaotic(s);
        test_reset(s);
        test_long_run(s);
        test_points_spread(s);
        test_determinism_and_controls(s);
    }
    if (failures != 0) {
        std::fprintf(stderr, "attractor tests: %d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("attractor tests: OK\n");
    return EXIT_SUCCESS;
}

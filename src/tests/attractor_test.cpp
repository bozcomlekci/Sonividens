// src/tests/attractor_test.cpp
// Offline checks for the strange-attractor engine (portable, no GL). Every
// attractor kind runs through the same checks; the per-kind expectations
// live in kExpect below.
#include "render/attractors.hpp"
#include "render/geometry_controls.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <tuple>
#include <vector>

using sonividens::render::attractor_spec;
using sonividens::render::control_palette;
using sonividens::render::GeometryControls;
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
// Aizawa and Thomas are weakly chaotic (~0.1) even at their best, hence the
// lower bars.
const Expectation kExpect[] = {
    {AttractorKind::Halvorsen, 0.10},
    {AttractorKind::Lorenz,    0.50},
    {AttractorKind::Aizawa,    0.05},
    {AttractorKind::Thomas,    0.05},
    {AttractorKind::Dadras,    0.25},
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
    // The trail ring must hold the longest trail the controls can ask for.
    const float longest = GeometryControls::step_scale(GeometryControls::kMaxTrailStep);
    check(s.trail_time > 0.0f &&
              s.trail_time * longest / s.trail_spacing <= static_cast<float>(AttractorSystem::kTrailCapacity) + 0.5f,
          s.name, "the longest trail fits in the trail ring");
    check(s.base_speed > 0.0f, s.name, "positive base speed");
    check(s.hue >= 0.0f && s.hue <= 1.0f, s.name, "hue in [0,1]");
}

// `count` points on the attractor, `gap` production steps apart.
std::vector<Vec3f> orbit_samples(const AttractorSpec& s, int count, int gap) {
    Vec3f p = s.seed;
    const int settle = static_cast<int>(s.settle_time / s.step);
    for (int i = 0; i < settle; ++i) p = AttractorSystem::rk4_step(s, p, s.param_default, s.step);
    std::vector<Vec3f> out;
    for (int k = 0; k < count; ++k) {
        for (int i = 0; i < gap; ++i) p = AttractorSystem::rk4_step(s, p, s.param_default, s.step);
        out.push_back(p);
    }
    return out;
}

// Mean gap between one RK4 step of size h and two steps of h/2 (Richardson
// estimate of the local error). For a 4th-order method it scales as h^5.
double local_error(const AttractorSpec& s, const std::vector<Vec3f>& pts, float h) {
    double sum = 0.0;
    for (const Vec3f& p : pts) {
        const Vec3f one  = AttractorSystem::rk4_step(s, p, s.param_default, h);
        const Vec3f half = AttractorSystem::rk4_step(s, p, s.param_default, 0.5f * h);
        const Vec3f two  = AttractorSystem::rk4_step(s, half, s.param_default, 0.5f * h);
        sum += dist1(one, two);
    }
    return sum / static_cast<double>(pts.size());
}

void test_rk4_order(const AttractorSpec& s) {
    const std::vector<Vec3f> pts = orbit_samples(s, 50, 200);
    float scale = 0.0f;
    for (const Vec3f& p : pts) scale = std::max({scale, std::fabs(p.x), std::fabs(p.y), std::fabs(p.z)});

    // At the production step the local error should be down at float
    // round-off (~2e-8 * scale per step).
    const double at_step = local_error(s, pts, s.step);
    check(at_step < 1e-6 * scale, s.name, "local error at the production step is negligible");

    // To see the order, grow h until the error at h/2 stands clear of
    // round-off; from there it must shrink ~32x per halving (h^5), where a
    // 3rd-order method would give 16x.
    float  h      = s.step;
    double coarse = 0.0, fine = 0.0;
    for (int i = 0; i < 12 && coarse == 0.0; ++i, h *= 2.0f) {
        fine = local_error(s, pts, 0.5f * h);
        if (fine > 3e-7 * scale) coarse = local_error(s, pts, h);
    }
    const double ratio = coarse / std::max(fine, 1e-30);
    std::printf("  %-10s RK4 local error at step %.1e (scale %.1f); per halving near h=%.3f: %.1fx (h^5 => 32)\n",
                s.name, at_step, scale, 0.5f * h, ratio);
    check(ratio > 22.0 && ratio < 45.0, s.name, "RK4 local error shrinks ~32x per step halving");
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

    // Dust should lie on the attractor the trails trace, and spread over it
    // rather than clump. Grid both into 12^3 cells of the trails' bounding box.
    // (Whether the flow itself is chaotic is test_band_is_chaotic's job.)
    Vec3f lo {1e30f, 1e30f, 1e30f}, hi {-1e30f, -1e30f, -1e30f};
    for (int l = 0; l < AttractorSystem::kMaxLeads; ++l) {
        for (std::size_t i = 0; i < sys.trail_size(); ++i) {
            const Vec3f& q = sys.trail_point(l, i);
            lo = {std::min(lo.x, q.x), std::min(lo.y, q.y), std::min(lo.z, q.z)};
            hi = {std::max(hi.x, q.x), std::max(hi.y, q.y), std::max(hi.z, q.z)};
        }
    }
    constexpr int G = 12;
    auto cell = [&](const Vec3f& q) {
        auto axis = [](float v, float a, float b) {
            return std::clamp(static_cast<int>((v - a) / std::max(b - a, 1e-6f) * G), 0, G - 1);
        };
        return std::make_tuple(axis(q.x, lo.x, hi.x), axis(q.y, lo.y, hi.y), axis(q.z, lo.z, hi.z));
    };
    std::set<std::tuple<int, int, int>> trail_cells, dust_cells;
    for (int l = 0; l < AttractorSystem::kMaxLeads; ++l) {
        for (std::size_t i = 0; i < sys.trail_size(); ++i) trail_cells.insert(cell(sys.trail_point(l, i)));
    }
    int on_trails = 0;
    for (int p = 0; p < AttractorSystem::kDustCount; ++p) {
        const auto c = cell(sys.dust_point(p, 0));
        dust_cells.insert(c);
        on_trails += trail_cells.count(c) > 0 ? 1 : 0;
    }
    const double coverage = static_cast<double>(dust_cells.size()) / static_cast<double>(trail_cells.size());
    std::printf("  %-10s dust covers %zu of the %zu grid cells the trails visit (%.0f%%)\n", s.name,
                dust_cells.size(), trail_cells.size(), coverage * 100.0);
    check(on_trails > AttractorSystem::kDustCount * 95 / 100, s.name, "dust lies on the attractor the trails trace");
    check(coverage > 0.3, s.name, "dust spreads over the attractor instead of clumping");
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

void test_controls() {
    const char* n = "controls";
    GeometryControls c;
    check(c.leads == 5 && c.palette == 0 && c.auto_rotate, n, "defaults: five leads, native palette, rotating");
    check(near(c.trail_scale(), 1.0f, 1e-6f) && near(c.speed_scale(), 1.0f, 1e-6f), n, "defaults: 1x trails and speed");
    check(GeometryControls::kMaxLeads == AttractorSystem::kMaxLeads, n, "lead limit matches the engine");

    for (int i = 0; i < 20; ++i) c.more_leads();
    check(c.leads == GeometryControls::kMaxLeads, n, "leads clamp high");
    for (int i = 0; i < 20; ++i) c.fewer_leads();
    check(c.leads == 1, n, "leads clamp at one");

    c.longer_trails();
    check(near(c.trail_scale(), std::sqrt(2.0f), 1e-5f), n, "trails step by sqrt(2)");
    for (int i = 0; i < 20; ++i) c.longer_trails();
    check(near(c.trail_scale(), 2.0f, 1e-5f), n, "trails clamp at 2x");
    for (int i = 0; i < 20; ++i) c.shorter_trails();
    check(near(c.trail_scale(), 0.25f, 1e-6f), n, "trails clamp at 0.25x");
    for (int i = 0; i < 20; ++i) c.faster();
    check(near(c.speed_scale(), 4.0f, 1e-5f), n, "speed clamps at 4x");
    for (int i = 0; i < 20; ++i) c.slower();
    check(near(c.speed_scale(), 0.25f, 1e-6f), n, "speed clamps at 0.25x");

    std::set<std::string> names;
    for (int i = 0; i < GeometryControls::kPaletteCount; ++i) {
        check(c.palette == i, n, "C steps through the palettes in order");
        names.insert(control_palette(c.palette).name);
        c.next_palette();
    }
    check(c.palette == 0, n, "palettes wrap round to native");
    check(names.size() == static_cast<std::size_t>(GeometryControls::kPaletteCount), n, "palette names are unique");
    check(std::string(control_palette(0).name) == "native", n, "palette 0 is native");
    check(&control_palette(-1) == &control_palette(GeometryControls::kPaletteCount - 1), n, "palette index wraps");

    c.toggle_auto_rotate();
    check(!c.auto_rotate, n, "T toggles auto-rotation");
    c.next_palette();
    c.reset();
    const GeometryControls fresh;
    check(c.leads == fresh.leads && c.trail_step == fresh.trail_step && c.speed_step == fresh.speed_step &&
              c.palette == fresh.palette && c.auto_rotate == fresh.auto_rotate,
          n, "0 resets every control");
}

void test_lorenz_equations() {
    const AttractorSpec& s = attractor_spec(AttractorKind::Lorenz);
    const Vec3f d = s.derivative({1.0f, 2.0f, 3.0f}, 28.0f);
    check(near(d.x, 10.0f * (2.0f - 1.0f), 1e-4f), s.name, "dx/dt");
    check(near(d.y, 1.0f * (28.0f - 3.0f) - 2.0f, 1e-4f), s.name, "dy/dt");
    check(near(d.z, 1.0f * 2.0f - 8.0f / 3.0f * 3.0f, 1e-4f), s.name, "dz/dt");
}

void test_aizawa_equations() {
    const AttractorSpec& s = attractor_spec(AttractorKind::Aizawa);
    const float x = 0.5f, y = -0.25f, z = 1.0f, e = 0.155f;
    const Vec3f d = s.derivative({x, y, z}, e);
    check(near(d.x, (z - 0.7f) * x - 3.5f * y, 1e-5f), s.name, "dx/dt");
    check(near(d.y, 3.5f * x + (z - 0.7f) * y, 1e-5f), s.name, "dy/dt");
    check(near(d.z, 0.6f + 0.95f * z - z * z * z / 3.0f - (x * x + y * y) * (1.0f + e * z) + 0.1f * z * x * x * x, 1e-5f),
          s.name, "dz/dt");
}

void test_thomas_equations() {
    const AttractorSpec& s = attractor_spec(AttractorKind::Thomas);
    const Vec3f d = s.derivative({0.5f, 1.0f, -2.0f}, 0.05f);
    check(near(d.x, std::sin(1.0f) - 0.05f * 0.5f, 1e-6f), s.name, "dx/dt");
    check(near(d.y, std::sin(-2.0f) - 0.05f * 1.0f, 1e-6f), s.name, "dy/dt");
    check(near(d.z, std::sin(0.5f) - 0.05f * -2.0f, 1e-6f), s.name, "dz/dt");
}

void test_dadras_equations() {
    const AttractorSpec& s = attractor_spec(AttractorKind::Dadras);
    const float x = 1.0f, y = -2.0f, z = 0.5f, c = 1.9f;
    const Vec3f d = s.derivative({x, y, z}, c);
    check(near(d.x, y - 3.0f * x + 2.7f * y * z, 1e-5f), s.name, "dx/dt");
    check(near(d.y, c * y - x * z + z, 1e-5f), s.name, "dy/dt");
    check(near(d.z, 2.0f * x * y - 9.0f * z, 1e-5f), s.name, "dz/dt");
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
    test_controls();
    test_halvorsen_equations();
    test_lorenz_equations();
    test_aizawa_equations();
    test_thomas_equations();
    test_dadras_equations();
    for (int k = 0; k < kAttractorKindCount; ++k) {
        const AttractorSpec& s = attractor_spec(static_cast<AttractorKind>(k));
        std::printf("[%s]\n", s.name);
        check(static_cast<int>(s.kind) == k, s.name, "spec table is in enum order");
        test_spec_is_consistent(s);
        test_rk4_order(s);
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

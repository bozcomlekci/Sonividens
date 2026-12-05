// src/tests/math_visuals_test.cpp
// Offline checks for the math visuals' simulations (portable, no GL):
// Fourier epicycles, the harmonograph, the double-pendulum fan, the Chladni
// plate and phyllotaxis.
#include "render/chladni.hpp"
#include "render/epicycles.hpp"
#include "render/harmonograph.hpp"
#include "render/pendulum_fan.hpp"
#include "render/phyllotaxis.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <array>
#include <cstdint>
#include <set>
#include <tuple>
#include <utility>
#include <vector>

using sonividens::render::ChladniMode;
using sonividens::render::ChladniPlate;
using sonividens::render::EpicycleSystem;
using sonividens::render::Phyllotaxis;
using sonividens::render::Harmonograph;
using sonividens::render::PendulumFan;
using sonividens::render::PendulumState;
using sonividens::render::Vec3f;

namespace {

int failures = 0;

void check(bool ok, const char* what, const char* detail = "") {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s %s\n", what, detail);
        ++failures;
    }
}

constexpr double kPi      = 3.14159265358979323846;
constexpr float  kFrameDt = 1.0f / 60.0f;

float length(const Vec3f& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

float distance(const Vec3f& a, const Vec3f& b) {
    return length({a.x - b.x, a.y - b.y, a.z - b.z});
}

const char* style_name(EpicycleSystem::Style s) {
    switch (s) {
        case EpicycleSystem::Style::Star:    return "star";
        case EpicycleSystem::Style::Polygon: return "polygon";
        default:                             return "organic";
    }
}

constexpr EpicycleSystem::Style kStyles[] = {EpicycleSystem::Style::Star, EpicycleSystem::Style::Polygon,
                                             EpicycleSystem::Style::Organic};

// A system showing only the given figure, every circle fully grown.
EpicycleSystem settled_figure(int symmetry, EpicycleSystem::Style style, float drive_level = 0.5f) {
    EpicycleSystem s(symmetry == 4 ? 5 : 4, 20, 1234u + static_cast<unsigned>(symmetry));
    s.new_figure(symmetry, style);
    const std::vector<float> drive(EpicycleSystem::kMaxCircles, drive_level);
    for (int i = 0; i < 600; ++i) s.update(drive.data(), EpicycleSystem::kMaxCircles, kFrameDt);  // 10 s
    return s;
}

// --- epicycles ---------------------------------------------------------------

void test_epicycle_frequencies() {
    for (int m = 2; m <= 9; ++m) {
        std::set<int> seen;
        int previous = 0;
        for (int k = 0; k < EpicycleSystem::kMaxCircles; ++k) {
            const int n = EpicycleSystem::frequency(m, k);
            check(((n - 1) % m + m) % m == 0, "epicycle frequency is 1 mod m");
            check(seen.insert(n).second, "epicycle frequencies are distinct");
            check(std::abs(n) >= std::abs(previous), "epicycle frequencies grow");
            previous = n;
        }
        check(EpicycleSystem::frequency(m, 0) == 1, "the first circle is the fundamental");
    }
}

void test_epicycle_symmetry() {
    for (const auto style : kStyles) {
        for (int m = 3; m <= 8; ++m) {
            const EpicycleSystem s    = settled_figure(m, style);
            const double         step = 2.0 * kPi / m;
            const std::complex<double> turn = std::polar(1.0, step);
            float worst = 0.0f;
            for (int i = 0; i < 64; ++i) {
                const double theta = 0.1 * i;
                const auto   a     = std::complex<double>(s.pen_at(theta));
                const auto   b     = std::complex<double>(s.pen_at(theta + step));
                worst = std::max(worst, static_cast<float>(std::abs(b - turn * a)));
            }
            check(worst < 1e-4f * s.extent(), "epicycle figure has m-fold symmetry", style_name(style));
        }
    }
}

void test_epicycle_chain_and_bounds() {
    std::vector<EpicycleSystem::Complex> joints;
    std::vector<float>                   radii;
    std::vector<int>                     slots;
    for (const auto style : kStyles) {
        EpicycleSystem s = settled_figure(5, style);
        for (int frame = 0; frame < 50; ++frame) {
            s.advance(0.013f);
            s.chain(joints, radii, slots);
            check(joints.size() == radii.size() + 1 && slots.size() == radii.size(), "chain sizes agree");
            check(std::abs(joints.back() - s.pen()) < 1e-3f * s.extent(), "chain ends at the pen", style_name(style));
            for (std::size_t i = 0; i < radii.size(); ++i) {
                check(std::abs(joints[i + 1] - joints[i]) <= radii[i] * 1.001f + 1e-6f, "joint lies on its circle");
            }
        }
        for (const auto& z : s.curve()) check(std::abs(z) <= s.extent() * 1.0001f, "curve stays within the extent");
        for (const auto& j : joints) check(std::abs(j) <= s.extent() * 1.0001f, "chain stays within the extent");
    }
}

void test_epicycle_circle_count() {
    std::vector<EpicycleSystem::Complex> joints;
    std::vector<float>                   radii;
    std::vector<int>                     slots;
    EpicycleSystem s(5, 20, 7u);
    const std::vector<float> drive(EpicycleSystem::kMaxCircles, 0.5f);
    for (int count : {8, 32, 4}) {
        s.set_circle_count(count);
        for (int i = 0; i < 600; ++i) s.update(drive.data(), EpicycleSystem::kMaxCircles, kFrameDt);
        s.chain(joints, radii, slots);
        check(static_cast<int>(radii.size()) == count, "circle count follows set_circle_count");
        check(s.circle_count() == count, "circle_count reports the count");
    }
}

void test_epicycle_drive() {
    // Harmonics flare with their drive; the fundamental barely changes.
    const EpicycleSystem quiet = settled_figure(5, EpicycleSystem::Style::Star, 0.0f);
    const EpicycleSystem loud  = settled_figure(5, EpicycleSystem::Style::Star, 1.0f);
    check(loud.extent() > quiet.extent() * 1.2f, "a louder spectrum grows the harmonics");
    const float tip_quiet = std::abs(quiet.pen_at(0.0)) - 0.9f;  // star tips sit at theta = 0
    const float tip_loud  = std::abs(loud.pen_at(0.0)) - 1.1f;
    check(tip_loud > tip_quiet * 2.0f, "a louder spectrum sharpens the star");
}

void test_epicycle_trail() {
    EpicycleSystem s = settled_figure(6, EpicycleSystem::Style::Organic);
    // A fresh system has no trail; one turn in uneven steps records one
    // sample per 1/kSamplesPerTurn of a turn, at the exact angles.
    EpicycleSystem t(6, 20, 99u);
    for (float step : {0.1f, 0.0001f, 0.25f, 0.2f, 0.07f, 0.25f, 0.1299f}) t.advance(step);
    const std::size_t n = t.trail_size();
    check(n >= EpicycleSystem::kSamplesPerTurn && n <= EpicycleSystem::kSamplesPerTurn + 1, "one turn records one turn of samples");
    const double step = 2.0 * kPi / EpicycleSystem::kSamplesPerTurn;
    float worst = 0.0f;
    for (std::size_t i = 0; i < std::min<std::size_t>(n, EpicycleSystem::kSamplesPerTurn); i += 7) {
        worst = std::max(worst, std::abs(t.trail_point(i) - t.pen_at(static_cast<double>(i) * step)));
    }
    check(worst < 1e-4f * t.extent(), "trail samples sit on the curve at their angles");
    check(t.theta() >= 0.0 && t.theta() < 2.0 * kPi, "theta stays within one turn");

    // The ring buffer keeps the newest kTrailCapacity samples.
    for (int i = 0; i < 40; ++i) s.advance(0.25f);
    check(s.trail_size() == static_cast<std::size_t>(EpicycleSystem::kTrailCapacity), "trail is capped");
}

void test_epicycle_crossfade() {
    // Starting a new figure never moves the pen at once, and while the
    // circles fade it moves only a little per frame.
    EpicycleSystem s = settled_figure(5, EpicycleSystem::Style::Star);
    const std::vector<float> drive(EpicycleSystem::kMaxCircles, 0.5f);
    const auto before = s.pen();
    s.new_figure(7, EpicycleSystem::Style::Organic);
    check(std::abs(s.pen() - before) < 1e-6f, "a new figure doesn't move the pen");
    check(s.symmetry() == 7 && s.style() == EpicycleSystem::Style::Organic, "a new figure takes its symmetry and style");
    float worst = 0.0f;
    auto  last  = s.pen();
    for (int frame = 0; frame < 240; ++frame) {
        s.update(drive.data(), EpicycleSystem::kMaxCircles, kFrameDt);
        s.advance(0.0005f);
        worst = std::max(worst, std::abs(s.pen() - last) / s.extent());
        last  = s.pen();
    }
    check(worst < 0.1f, "the pen moves smoothly while figures crossfade");
    // Once faded, only the new figure remains: it has 7-fold symmetry.
    const std::complex<double> turn = std::polar(1.0, 2.0 * kPi / 7.0);
    const auto a = std::complex<double>(s.pen_at(0.3));
    const auto b = std::complex<double>(s.pen_at(0.3 + 2.0 * kPi / 7.0));
    check(std::abs(b - turn * a) < 1e-3 * s.extent(), "the old figure is gone after the crossfade");
}

// --- harmonograph ------------------------------------------------------------

void test_harmonograph_ratio_sets() {
    std::set<std::pair<int, int>> seen;
    for (int i = 0; i < Harmonograph::kRatioSetCount; ++i) {
        const auto& r = Harmonograph::ratio_set(i);
        check(r.p >= 1 && r.q >= 1 && r.p != r.q, "ratio set has two different multipliers");
        check(std::gcd(r.p, r.q) == 1, "ratio set is in lowest terms (a (p + q)-pointed rosette)");
        check(seen.insert({r.p, r.q}).second, "ratio sets are distinct");
    }
    check(&Harmonograph::ratio_set(-1) == &Harmonograph::ratio_set(Harmonograph::kRatioSetCount - 1),
          "ratio_set wraps");
}

void test_harmonograph_frequencies() {
    Harmonograph h(5u);
    h.set_detune(0.0f);
    h.set_ratios(3);
    for (int i = 0; i < 40; ++i) h.advance(0.5f);
    const auto& r = Harmonograph::ratio_set(3);
    for (int k = 0; k < Harmonograph::kOscillators; ++k) {
        const float want = Harmonograph::kBaseFrequency * static_cast<float>(k < 3 ? r.p : r.q);
        check(std::fabs(h.target_frequency(k) - want) < 1e-6f, "without detune the frequencies sit on the ratio");
        check(std::fabs(h.frequency(k) - want) < 1e-4f * want, "the frequencies glide to the targets");
    }
    h.set_detune(1.0f);
    for (int k = 0; k < Harmonograph::kOscillators; ++k) {
        const float base = Harmonograph::kBaseFrequency * static_cast<float>(k < 3 ? r.p : r.q);
        check(std::fabs(h.target_frequency(k) / base - 1.0f) <= Harmonograph::kMaxDetune * 1.0001f,
              "detune stays within kMaxDetune");
    }
    // The two circles of the rosette are tuned apart, so it precesses.
    check(std::fabs(h.target_frequency(0) / static_cast<float>(r.p) - h.target_frequency(3) / static_cast<float>(r.q)) > 1e-5f,
          "detune makes the rosette precess");
}

void test_harmonograph_bounds_and_continuity() {
    Harmonograph h(11u);
    h.drive(1.0f, 10.0f);
    float worst_step = 0.0f;
    const float limit = Harmonograph::max_extent() * 1.0001f;
    for (int round = 0; round < 6; ++round) {
        h.set_ratios(round);  // glides in while the pen keeps drawing
        for (int i = 0; i < 40; ++i) h.advance(0.37f);
        const std::size_t n = h.trail_size();
        for (std::size_t i = 0; i < n; ++i) {
            const Vec3f& p = h.trail_point(i);
            if (std::fabs(p.x) > limit || std::fabs(p.y) > limit || std::fabs(p.z) > limit) {
                check(false, "harmonograph stays within max_extent");
                return;
            }
            if (i > 0) worst_step = std::max(worst_step, distance(p, h.trail_point(i - 1)));
        }
    }
    // A jump (from a kick or a ratio change) would be ~1 unit; smooth
    // motion moves well under 0.1 between samples.
    check(worst_step < 0.1f, "the pen never jumps");
}

void test_harmonograph_swing() {
    Harmonograph h(3u);
    check(std::fabs(h.swing() - Harmonograph::kStartSwing) < 1e-5f, "swing starts at kStartSwing");
    for (int i = 0; i < 600; ++i) h.advance(0.5f);  // 300 time units, no drive
    for (int k = 0; k < Harmonograph::kOscillators; ++k) {
        check(std::fabs(h.amplitude(k) - Harmonograph::weight(k) * Harmonograph::kMinSwing) < 1e-6f,
              "undriven swings decay to the floor");
    }
    h.drive(0.8f, 10.0f);
    for (int i = 0; i < 100; ++i) h.advance(0.5f);
    check(h.swing() > 0.8f * 0.98f && h.swing() <= 0.8f + 1e-5f, "a drive pumps the swing up to its target");
    h.drive(1.0f, 0.0f);  // rate 0: the drive does nothing
    const float s0 = h.swing();
    for (int i = 0; i < 20; ++i) h.advance(0.5f);
    check(h.swing() < s0, "without a drive rate the swing decays");
    // Each circle stays round: its x and y swing alike.
    check(std::fabs(h.amplitude(0) - h.amplitude(1)) < 1e-6f, "the p circle stays round");
    check(std::fabs(h.amplitude(3) - h.amplitude(4)) < 1e-6f, "the q circle stays round");
}

void test_harmonograph_trail_spacing() {
    Harmonograph h(17u);
    double total = 0.0;
    const float steps[] = {0.013f, 0.37f, 0.0001f, 0.5f, 0.25f, 0.0039f, 0.111f};
    for (int round = 0; round < 50; ++round) {
        for (float s : steps) {
            h.advance(s);
            total += s;
        }
    }
    const double expected = total / Harmonograph::kSampleSpacing;
    check(std::fabs(static_cast<double>(h.trail_size()) - expected) <= 2.0, "one trail sample per kSampleSpacing");
}

// --- pendulum fan -------------------------------------------------------------

void test_pendulum_energy_conserved() {
    PendulumState s {2.0f, 2.5f, 0.0f, 0.0f};
    const float e0 = PendulumFan::energy(s);
    float worst = 0.0f;
    for (int i = 0; i < 480 * 20; ++i) {  // 20 s
        s = PendulumFan::rk4(s, PendulumFan::kStep);
        worst = std::max(worst, std::fabs(PendulumFan::energy(s) - e0));
    }
    check(worst < 0.01f, "energy is conserved without the thermostat");
}

void test_pendulum_normal_modes() {
    // Small swings: modes with theta2 = +-sqrt(2) theta1 and
    // omega^2 = (2 -+ sqrt(2)) g for unit masses and arms.
    const float eps = 0.01f;
    for (int mode = 0; mode < 2; ++mode) {
        const float ratio  = mode == 0 ? std::sqrt(2.0f) : -std::sqrt(2.0f);
        const float omega  = std::sqrt((mode == 0 ? 2.0f - std::sqrt(2.0f) : 2.0f + std::sqrt(2.0f)) * PendulumFan::kGravity);
        const int   steps  = static_cast<int>(std::lround(2.0 * kPi / omega / PendulumFan::kStep));
        PendulumState s {eps, ratio * eps, 0.0f, 0.0f};
        float max_t1 = 0.0f;
        for (int i = 0; i < steps / 2; ++i) s = PendulumFan::rk4(s, PendulumFan::kStep);
        check(std::fabs(s.t1 + eps) < 0.02f * eps, "a normal mode swings to the other side in half a period");
        for (int i = steps / 2; i < steps; ++i) {
            s      = PendulumFan::rk4(s, PendulumFan::kStep);
            max_t1 = std::max(max_t1, std::fabs(s.t1));
        }
        check(std::fabs(s.t1 - eps) < 0.02f * eps && std::fabs(s.t2 - ratio * eps) < 0.02f * eps,
              "a normal mode returns after one period");
        check(max_t1 < eps * 1.02f, "a normal mode keeps its shape");
    }
}

void advance_for(PendulumFan& fan, float seconds) {
    const long frames = std::lround(seconds / 0.05f);
    for (long i = 0; i < frames; ++i) fan.advance(0.05f);
}

void test_pendulum_chaos() {
    PendulumFan wild(2.2f, 2.4f);
    advance_for(wild, 10.0f);
    check(wild.spread(20) > 0.3f, "high-energy pendulums peel apart");

    PendulumFan calm(0.3f, 0.4f);
    advance_for(calm, 10.0f);
    check(calm.spread(20) < 0.02f, "low-energy pendulums stay together");
    check(calm.spread(1) == 0.0f, "spread of one pendulum is zero");
}

void test_pendulum_geometry_and_trail() {
    PendulumFan fan(2.2f, 2.4f);
    check(fan.trail_size() == 0, "a released fan has no trail");
    advance_for(fan, 2.0f);
    const std::size_t expected = static_cast<std::size_t>(2.0f / (PendulumFan::kStep * PendulumFan::kStepsPerSample));
    check(fan.trail_size() + 2 >= expected && fan.trail_size() <= expected + 2, "trail samples at 240 Hz");
    for (int i = 0; i < PendulumFan::kMaxPendulums; ++i) {
        const PendulumState& s = fan.state(i);
        check(std::fabs(length(PendulumFan::inner_bob(s)) - 1.0f) < 1e-5f, "inner bob is one arm from the pivot");
        check(std::fabs(distance(PendulumFan::outer_bob(s), PendulumFan::inner_bob(s)) - 1.0f) < 1e-5f,
              "outer bob is one arm from the inner bob");
        check(std::fabs(s.t1) <= 3.1416f && std::fabs(s.t2) <= 3.1416f, "angles stay wrapped");
    }
    for (std::size_t j = 0; j < fan.trail_size(); j += 13) {
        check(length(fan.trail_point(7, j)) <= 2.0f + 1e-5f, "trail stays within reach");
    }
    advance_for(fan, 10.0f);
    check(fan.trail_size() == static_cast<std::size_t>(PendulumFan::kTrailCapacity), "trail is capped");
}

void test_pendulum_kick_and_thermostat() {
    PendulumFan fan(1.0f, 1.3f);
    advance_for(fan, 1.0f);
    const float spread = fan.spread(PendulumFan::kMaxPendulums);
    const float e0     = PendulumFan::energy(fan.state(0));
    fan.kick(1.0f);
    check(PendulumFan::energy(fan.state(0)) > e0 + 1.0f, "a kick adds energy");
    check(std::fabs(fan.spread(PendulumFan::kMaxPendulums) - spread) < 1e-6f, "a kick moves every pendulum alike");

    // The thermostat brings the energy to its target, down and up.
    for (const float target : {-5.0f, 15.0f}) {
        fan.set_thermostat(target, 0.6f);
        advance_for(fan, 40.0f);
        float mean = 0.0f;
        for (int i = 0; i < PendulumFan::kMaxPendulums; ++i) mean += PendulumFan::energy(fan.state(i));
        mean /= static_cast<float>(PendulumFan::kMaxPendulums);
        check(std::fabs(mean - target) < 2.0f, "the thermostat settles on its target energy");
    }
}

void test_pendulum_resync() {
    PendulumFan fan(2.2f, 2.4f);
    advance_for(fan, 12.0f);
    check(fan.spread(PendulumFan::kMaxPendulums) > 0.3f, "the fan has scattered");
    fan.resync();
    check(fan.spread(PendulumFan::kMaxPendulums) < 0.01f, "resync gathers the fan");
    bool same = true;
    for (int i = 1; i < PendulumFan::kMaxPendulums && same; ++i) {
        for (std::size_t j = 0; j < fan.trail_size(); ++j) {
            if (distance(fan.trail_point(i, j), fan.trail_point(0, j)) != 0.0f) {
                same = false;
                break;
            }
        }
    }
    check(same, "resync gives every pendulum pendulum 0's trail");
    advance_for(fan, 12.0f);
    check(fan.spread(PendulumFan::kMaxPendulums) > 0.3f, "a gathered fan peels apart again");
}

// --- Chladni plate ---

// Z straight from its formula, in double, to check the plate's recurrence.
double chladni_direct(const ChladniMode& md, double x, double y) {
    const double u = 0.5 * (x + 1.0), v = 0.5 * (y + 1.0);
    return std::cos(md.n * kPi * u) * std::cos(md.m * kPi * v) +
           md.sign * std::cos(md.m * kPi * u) * std::cos(md.n * kPi * v);
}

// A small portable generator for test points, -1..1.
struct TestRandom {
    std::uint32_t s = 7u;
    float next() {
        s = s * 1664525u + 1013904223u;
        return static_cast<float>(s >> 8) / 16777216.0f * 2.0f - 1.0f;
    }
};

void test_chladni_modes() {
    const auto& modes = ChladniPlate::modes();
    check(modes.size() >= 24, "the Chladni plate has a wide range of modes");
    bool valid = true, sorted = true;
    std::set<std::tuple<int, int, int>> seen;
    for (std::size_t i = 0; i < modes.size(); ++i) {
        const ChladniMode& md = modes[i];
        valid = valid && md.n != md.m && md.n >= 1 && md.m >= 1 && md.n <= ChladniPlate::kMaxOrder &&
                md.m <= ChladniPlate::kMaxOrder && std::fabs(std::fabs(md.sign) - 1.0f) < 1e-6f;
        if (i > 0) {
            const ChladniMode& p = modes[i - 1];
            sorted = sorted && p.n * p.n + p.m * p.m <= md.n * md.n + md.m * md.m;
        }
        seen.insert({md.n, md.m, md.sign > 0.0f ? 1 : -1});
    }
    check(valid, "every mode has n != m, both within the plate's orders, and a sign of +-1");
    check(sorted, "the modes run from low to high frequency");
    check(seen.size() == modes.size(), "no mode is listed twice");
}

void test_chladni_displacement() {
    TestRandom rnd;
    double worst = 0.0, worst_grad = 0.0;
    for (const ChladniMode& md : ChladniPlate::modes()) {
        for (int k = 0; k < 40; ++k) {
            const float x = rnd.next(), y = rnd.next();
            float dx = 0.0f, dy = 0.0f;
            const float z = ChladniPlate::displacement(md, x, y, dx, dy);
            worst = std::max(worst, std::fabs(z - chladni_direct(md, x, y)));
            const double h  = 1e-5;
            const double fx = (chladni_direct(md, x + h, y) - chladni_direct(md, x - h, y)) / (2.0 * h);
            const double fy = (chladni_direct(md, x, y + h) - chladni_direct(md, x, y - h)) / (2.0 * h);
            worst_grad = std::max({worst_grad, std::fabs(dx - fx), std::fabs(dy - fy)});
        }
    }
    check(worst < 1e-4, "the displacement is cos(n pi u) cos(m pi v) + s cos(m pi u) cos(n pi v)");
    check(worst_grad < 1e-3, "its gradient matches finite differences");
}

void test_chladni_symmetry() {
    // Swapping x and y swaps the two terms: an antisymmetric mode changes
    // sign, so its diagonal is a nodal line, and a symmetric one stays.
    bool anti = true, sym = true, diagonal = true;
    for (const ChladniMode& md : ChladniPlate::modes()) {
        float dx = 0.0f, dy = 0.0f;
        for (float x = -0.95f; x < 1.0f; x += 0.15f) {
            for (float y = -0.95f; y < 1.0f; y += 0.15f) {
                const float a = ChladniPlate::displacement(md, x, y, dx, dy);
                const float b = ChladniPlate::displacement(md, y, x, dx, dy);
                if (md.sign < 0.0f) anti = anti && std::fabs(a + b) < 1e-4f;
                else                sym  = sym && std::fabs(a - b) < 1e-4f;
            }
            if (md.sign < 0.0f) diagonal = diagonal && std::fabs(ChladniPlate::displacement(md, x, x, dx, dy)) < 1e-4f;
        }
    }
    check(anti, "an antisymmetric mode changes sign when x and y swap");
    check(sym, "a symmetric mode is unchanged when x and y swap");
    check(diagonal, "so an antisymmetric mode has a nodal line on the diagonal");
}

void test_chladni_settles() {
    const int last = static_cast<int>(ChladniPlate::modes().size()) - 1;
    for (const int index : {0, last / 2, last}) {
        ChladniPlate plate(4000, 11u);
        plate.set_mode(index, 0.0f);
        plate.advance(kFrameDt, 0.6f, 0.01f);
        const float start = plate.unrest();
        for (int f = 0; f < 180; ++f) plate.advance(kFrameDt, 0.6f, 0.01f);
        const float end    = plate.unrest();
        bool        inside = true;
        for (int i = 0; i < plate.grain_count(); ++i) {
            inside = inside && std::fabs(plate.x(i)) <= 1.0f && std::fabs(plate.y(i)) <= 1.0f;
        }
        char detail[96];
        std::snprintf(detail, sizeof detail, "(mode %d: unrest %.3f -> %.4f)", index, start, end);
        check(start > 0.15f && end < 0.1f * start, "the sand gathers on the nodal lines within 3 s", detail);
        check(inside, "the sand stays on the plate");
    }
}

void test_chladni_drift_never_overshoots() {
    // On a still plate the sand only slides down toward the nodes: even on
    // the finest mode no grain crosses its nodal line in a step, so |Z|
    // under the sand keeps falling.
    const int last = static_cast<int>(ChladniPlate::modes().size()) - 1;
    for (const int index : {last, last - 1}) {
        ChladniPlate plate(3000, 5u);
        plate.set_mode(index, 0.0f);
        int   crossings = 0;
        bool  falls     = true;
        float before    = 1e9f;
        for (int f = 0; f < 120; ++f) {
            std::vector<float> sign(static_cast<std::size_t>(plate.grain_count()));
            float dx = 0.0f, dy = 0.0f;
            for (int i = 0; i < plate.grain_count(); ++i) sign[static_cast<std::size_t>(i)] = plate.field(plate.x(i), plate.y(i), dx, dy);
            plate.advance(kFrameDt, 0.0f, 0.0f);
            double sum = 0.0;
            for (int i = 0; i < plate.grain_count(); ++i) {
                const float z = plate.field(plate.x(i), plate.y(i), dx, dy);
                if (z * sign[static_cast<std::size_t>(i)] < 0.0f && std::fabs(z) > 1e-3f) ++crossings;
                sum += std::fabs(z);
            }
            const float mean = static_cast<float>(sum / plate.grain_count());
            falls  = falls && mean <= before + 1e-6f;
            before = mean;
        }
        char detail[64];
        std::snprintf(detail, sizeof detail, "(%d crossings)", crossings);
        check(crossings == 0, "the sand never jumps across a nodal line while the plate is still", detail);
        check(falls, "and |Z| under the sand keeps falling");
    }
}

void test_chladni_glide() {
    ChladniPlate plate(500, 3u);
    plate.set_mode(4, 0.0f);
    const int   to = 20;
    const float x = 0.31f, y = -0.47f;
    float       dx = 0.0f, dy = 0.0f;
    const float before = plate.field(x, y, dx, dy);
    const float target = ChladniPlate::displacement(ChladniPlate::modes()[to], x, y, dx, dy);
    check(std::fabs(target - before) > 0.5f, "(test setup: the two modes differ at the probe)");

    plate.set_mode(to, 1.5f);
    check(plate.mode() == to && plate.glide() == 0.0f, "a new mode starts a glide");
    float prev = plate.field(x, y, dx, dy);
    check(std::fabs(prev - before) < 1e-6f, "a glide starts from the old displacement");
    float worst = 0.0f;
    for (int f = 0; f < 100; ++f) {  // 1.67 s
        plate.advance(kFrameDt, 0.6f, 0.01f);
        const float z = plate.field(x, y, dx, dy);
        worst = std::max(worst, std::fabs(z - prev));
        prev  = z;
    }
    check(plate.glide() == 1.0f && std::fabs(prev - target) < 1e-5f, "and ends on the new one");
    check(worst < 0.1f, "the displacement changes smoothly during a glide");

    // The sand follows the lines to the new figure.
    for (int f = 0; f < 180; ++f) plate.advance(kFrameDt, 0.6f, 0.01f);
    double sum = 0.0;
    for (int i = 0; i < plate.grain_count(); ++i) {
        sum += 0.5 * std::fabs(ChladniPlate::displacement(ChladniPlate::modes()[to], plate.x(i), plate.y(i), dx, dy));
    }
    check(sum / plate.grain_count() < 0.03, "the sand settles on the new figure's lines");
}

void test_chladni_grain_count() {
    ChladniPlate plate(1000, 9u);
    for (int f = 0; f < 30; ++f) plate.advance(kFrameDt, 0.6f, 0.01f);
    const float x5 = plate.x(5), y5 = plate.y(5);
    plate.set_grain_count(3000);
    check(plate.grain_count() == 3000 && plate.x(5) == x5 && plate.y(5) == y5, "adding grains leaves the others where they were");
    bool inside = true;
    for (int i = 1000; i < 3000; ++i) inside = inside && std::fabs(plate.x(i)) <= 1.0f && std::fabs(plate.y(i)) <= 1.0f;
    check(inside, "new grains land on the plate");
    plate.set_grain_count(500);
    check(plate.grain_count() == 500 && plate.x(5) == x5, "removing grains keeps the first ones");
    plate.set_grain_count(ChladniPlate::kMaxGrains + 100);
    check(plate.grain_count() == ChladniPlate::kMaxGrains, "the sand is capped at kMaxGrains");
}

// --- phyllotaxis ---

std::array<float, 2> seed_at(const Phyllotaxis& head, int rank, float twist = 0.0f, float spin = 0.0f) {
    std::array<float, 2> p {};
    Phyllotaxis::position(head.age(rank), head.angle(rank), twist, spin, p[0], p[1]);
    return p;
}

float seed_distance(const std::array<float, 2>& a, const std::array<float, 2>& b) {
    return std::hypot(a[0] - b[0], a[1] - b[1]);
}

void test_phyllotaxis_angles() {
    const double phi    = (1.0 + std::sqrt(5.0)) / 2.0;
    const double golden = kPi * (3.0 - std::sqrt(5.0));  // 137.508 deg
    check(std::fabs(Phyllotaxis::divergence(0) - golden) < 1e-6, "family 0 is the golden angle");
    bool noble = true;
    for (int f = 0; f < Phyllotaxis::kFamilies; ++f) {
        noble = noble && std::fabs(Phyllotaxis::divergence(f) - 2.0 * kPi / (f + 2 + 1.0 / phi)) < 1e-6;
    }
    check(noble, "family f is the noble angle 2 pi / (f + 2 + 1/phi)");
}

void test_phyllotaxis_spiral_counts() {
    const int fibonacci[] = {1, 2, 3, 5, 8, 13, 21, 34, 55, 89, 144};
    const int lucas[]     = {1, 3, 4, 7, 11, 18, 29, 47, 76, 123};
    bool fib_ok = true, lucas_ok = true;
    for (int i = 0; i < 11; ++i) fib_ok = fib_ok && Phyllotaxis::spiral_count(0, i) == fibonacci[i];
    for (int i = 0; i < 10; ++i) lucas_ok = lucas_ok && Phyllotaxis::spiral_count(1, i) == lucas[i];
    check(fib_ok, "the golden angle's spiral counts are the Fibonacci numbers");
    check(lucas_ok, "family 1's are the Lucas numbers 1, 3, 4, 7, 11, 18, 29, 47, ...");
    check(Phyllotaxis::spirals_near(0, 50.0f) == 55 && Phyllotaxis::spirals_near(0, 40.0f) == 34 &&
              Phyllotaxis::spirals_near(1, 37.0f) == 29,
          "spirals_near picks the nearest count");
}

void test_phyllotaxis_packing() {
    // Grown at one angle, the head is Vogel's: the nearest neighbours of a
    // seed lie along the family's spirals, so their ids differ by its
    // spiral counts, and the seeds are as far apart at the centre as at the rim.
    bool on_spirals = true, even = true;
    for (int family = 0; family < Phyllotaxis::kFamilies; ++family) {
        Phyllotaxis head(0);
        head.set_family(family);
        head.grow(2000.0);
        std::vector<std::array<float, 2>> pos(static_cast<std::size_t>(head.count()));
        for (int r = 0; r < head.count(); ++r) pos[static_cast<std::size_t>(r)] = seed_at(head, r);
        std::set<int> counts;
        for (int i = 0; i < 16; ++i) counts.insert(Phyllotaxis::spiral_count(family, i));
        auto nearest = [&](int rank, float& gap) {
            float best = 1e9f;
            int   who  = rank;
            for (int r = 0; r < head.count(); ++r) {
                if (r == rank) continue;
                const float d = seed_distance(pos[static_cast<std::size_t>(rank)], pos[static_cast<std::size_t>(r)]);
                if (d < best) { best = d; who = r; }
            }
            gap = best;
            return std::abs(who - rank);
        };
        float inner = 0.0f, outer = 0.0f;
        for (int k = 0; k < 20; ++k) {
            float gap = 0.0f;
            // A seed's rank is about its age.
            on_spirals = on_spirals && counts.count(nearest(1000 + k, gap)) == 1;
            outer += gap;
            on_spirals = on_spirals && counts.count(nearest(150 + k, gap)) == 1;
            inner += gap;
        }
        even = even && std::fabs(inner / outer - 1.0f) < 0.12f;
    }
    check(on_spirals, "a seed's nearest neighbour lies along one of its family's spirals");
    check(even, "the seeds pack as densely at the centre as at the rim");
}

void test_phyllotaxis_spiral_rank() {
    // Seeds `count` apart share a spiral, and the ranks follow the spirals
    // round the head: rank r starts near the angle 2 pi r / count.
    bool shared = true, ordered = true;
    const std::pair<int, int> cases[] = {{0, 34}, {0, 55}, {1, 29}, {1, 47}, {2, 37}, {3, 45}};
    for (const auto& [family, count] : cases) {
        for (std::int64_t id = 0; id < 300; ++id) {
            shared = shared && Phyllotaxis::spiral_rank(family, count, id) == Phyllotaxis::spiral_rank(family, count, id + count);
        }
        for (int j = 0; j < count; ++j) {
            const double start = std::fmod(j * static_cast<double>(Phyllotaxis::divergence(family)), 2.0 * kPi);
            const double want  = 2.0 * kPi * Phyllotaxis::spiral_rank(family, count, j) / count;
            double       off   = std::fabs(start - want);
            off                = std::min(off, 2.0 * kPi - off);
            ordered            = ordered && off < kPi / count;
        }
    }
    check(shared, "seeds a spiral count apart share a spiral");
    check(ordered, "neighbouring spirals get neighbouring ranks");
}

void test_phyllotaxis_growth() {
    // Growth moves every seed outward a little at a time, and a new
    // divergence angle leaves the seeds already born where they were: only
    // the newborns take it, so a new arrangement grows from the centre.
    Phyllotaxis a(1500), b(1500);
    b.set_family(1);
    const std::int64_t tracked = a.id(400);
    float worst = 0.0f;
    auto  where = [&](const Phyllotaxis& h) { return seed_at(h, static_cast<int>(h.id(0) - tracked)); };
    auto  prev  = where(a);
    for (int step = 0; step < 750; ++step) {
        a.grow(0.4);
        b.grow(0.4);
        const auto now = where(a);
        worst = std::max(worst, seed_distance(now, prev));
        prev  = now;
    }
    check(worst < 0.05f, "growing moves a seed smoothly outward");
    float moved = 0.0f;
    for (int r = 300; r < 1500; ++r) moved = std::max(moved, seed_distance(seed_at(a, r), seed_at(b, r)));
    check(moved < 1e-6f, "a new divergence angle never moves the seeds already born");
    check(b.family_of(0) == 1 && b.family_of(299) == 1 && b.family_of(301) == 0 && a.family_of(0) == 0,
          "only the newborn seeds take the new angle");
}

void test_phyllotaxis_twist() {
    // A twist detunes the divergence angle of the whole head: twisted by
    // tau (and turned back by tau times the phase), seed id sits where
    // Vogel's model with the angle divergence - tau puts it.
    Phyllotaxis head(2000);
    const float  tau   = 0.004f;
    const double phase = head.phase();
    float        worst = 0.0f;
    for (int r = 0; r < head.count(); r += 7) {
        const double id = static_cast<double>(head.id(r));
        const auto   p  = seed_at(head, r, tau, static_cast<float>(-std::fmod(tau * phase, 2.0 * kPi)));
        const double a  = id * (static_cast<double>(Phyllotaxis::divergence(0)) - tau);
        const double rr = std::sqrt(head.age(r));
        worst = std::max(worst, seed_distance(p, {static_cast<float>(rr * std::cos(a)), static_cast<float>(rr * std::sin(a))}));
    }
    check(worst < 0.02f, "a twist is the same as detuning the divergence angle");
}

void test_phyllotaxis_long_gap() {
    // One huge step keeps only the newest seeds, at the angles that many
    // small steps would give them.
    Phyllotaxis a(0), b(0);
    a.grow(10000.0);
    for (int i = 0; i < 10000; ++i) b.grow(1.0);
    check(a.count() == b.count() && a.count() >= Phyllotaxis::kMaxSeeds, "a long gap keeps enough seeds");
    float worst = 0.0f;
    for (int r = 0; r < Phyllotaxis::kMaxSeeds; ++r) {
        float d = std::fabs(a.angle(r) - b.angle(r));
        d       = std::min(d, static_cast<float>(2.0 * kPi) - d);
        worst   = std::max(worst, d);
    }
    check(a.id(0) == b.id(0) && worst < 1e-4f, "and they sit where small steps would put them");
}

} // namespace

int main() {
    test_epicycle_frequencies();
    test_epicycle_symmetry();
    test_epicycle_chain_and_bounds();
    test_epicycle_circle_count();
    test_epicycle_drive();
    test_epicycle_trail();
    test_epicycle_crossfade();

    test_harmonograph_ratio_sets();
    test_harmonograph_frequencies();
    test_harmonograph_bounds_and_continuity();
    test_harmonograph_swing();
    test_harmonograph_trail_spacing();

    test_pendulum_energy_conserved();
    test_pendulum_normal_modes();
    test_pendulum_chaos();
    test_pendulum_geometry_and_trail();
    test_pendulum_kick_and_thermostat();
    test_pendulum_resync();

    test_chladni_modes();
    test_chladni_displacement();
    test_chladni_symmetry();
    test_chladni_settles();
    test_chladni_drift_never_overshoots();
    test_chladni_glide();
    test_chladni_grain_count();

    test_phyllotaxis_angles();
    test_phyllotaxis_spiral_counts();
    test_phyllotaxis_packing();
    test_phyllotaxis_spiral_rank();
    test_phyllotaxis_growth();
    test_phyllotaxis_twist();
    test_phyllotaxis_long_gap();

    if (failures != 0) {
        std::fprintf(stderr, "math visuals tests: %d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("math visuals tests: all passed\n");
    return EXIT_SUCCESS;
}

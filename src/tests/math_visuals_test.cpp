// src/tests/math_visuals_test.cpp
// Offline checks for the math visuals' simulations (portable, no GL):
// Fourier epicycles, the harmonograph and the double-pendulum fan.
#include "render/epicycles.hpp"
#include "render/harmonograph.hpp"
#include "render/pendulum_fan.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <numeric>
#include <set>
#include <vector>

using sonividens::render::EpicycleSystem;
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

    if (failures != 0) {
        std::fprintf(stderr, "math visuals tests: %d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("math visuals tests: all passed\n");
    return EXIT_SUCCESS;
}

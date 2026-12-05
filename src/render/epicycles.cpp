#include "render/epicycles.hpp"

#include <algorithm>
#include <cmath>

namespace sonividens::render {
namespace {

constexpr double kTwoPi = 6.283185307179586;

float approach(float current, float target, float rate, float dt) {
    return current + (target - current) * (1.0f - std::exp(-rate * dt));
}

} // namespace

int EpicycleSystem::frequency(int symmetry, int k) {
    if (k <= 0) return 1;
    const int j = (k + 1) / 2;
    return k % 2 == 1 ? 1 - j * symmetry : 1 + j * symmetry;
}

EpicycleSystem::EpicycleSystem(int symmetry, int circles, std::uint32_t seed)
    : rng_(seed) {
    count_ = std::clamp(circles, 1, kMaxCircles);
    trail_.assign(kTrailCapacity, Complex {});
    curve_.assign(kCurveSamples, Complex {});
    new_figure(symmetry, Style::Star);
    for (Circle& c : circles_) {  // the first figure starts fully grown
        c.weight = c.target;
        c.drive  = 0.5f;
    }
    refresh_curve();
}

void EpicycleSystem::new_figure(int symmetry, Style style) {
    symmetry_ = std::max(symmetry, 2);
    style_    = style;
    ++figure_;
    for (Circle& c : circles_) c.target = 0.0f;

    // Stars and polygons: radii fall off as |n|^-p. Organic shapes: each
    // circle takes a random share of 1/|n|, the radius at which it alone
    // would put a cusp in the curve. The first harmonic often goes past it,
    // looping each of the m petals; the rest stay well under it and shrink
    // with their rank, so the petals stay smooth.
    const float p = style == Style::Star ? 1.3f : 1.2f;
    std::uniform_real_distribution<float> any_phase(0.0f, static_cast<float>(kTwoPi));
    std::uniform_real_distribution<float> petal(0.8f, 1.6f);
    std::uniform_real_distribution<float> share(0.1f, 0.5f);
    for (int k = 0; k < kMaxCircles; ++k) {
        Circle c;
        c.freq   = frequency(symmetry_, k);
        c.slot   = k;
        c.figure = figure_;
        const float n = static_cast<float>(std::abs(c.freq));
        c.base = style != Style::Organic ? std::pow(n, -p)
               : k == 0                  ? 1.0f
               : k == 1                  ? petal(rng_) / n
                                         : share(rng_) * std::pow(static_cast<float>(k), -1.5f) / n;
        c.phase  = style == Style::Star      ? 0.0f
                 : style == Style::Polygon   ? (k % 2 == 1 ? static_cast<float>(kTwoPi / 2.0) : 0.0f)
                                             : any_phase(rng_);
        c.target = k < count_ ? 1.0f : 0.0f;
        circles_.push_back(c);
    }
}

void EpicycleSystem::set_circle_count(int n) {
    count_ = std::clamp(n, 1, kMaxCircles);
    for (Circle& c : circles_) {
        if (c.figure == figure_) c.target = c.slot < count_ ? 1.0f : 0.0f;
    }
}

float EpicycleSystem::radius(const Circle& c) const {
    // The fundamental stays steady so the figure keeps its size; higher
    // harmonics flare with their band.
    const float drive = c.slot == 0 ? 0.9f + 0.2f * c.drive : 0.45f + 1.1f * c.drive;
    return c.base * drive * c.weight;
}

void EpicycleSystem::update(const float* drive, int n, float wall_dt) {
    for (Circle& c : circles_) {
        const float d = c.slot < n ? std::clamp(drive[c.slot], 0.0f, 1.0f) : 0.0f;
        c.drive  = approach(c.drive, d, d > c.drive ? 8.0f : 3.0f, wall_dt);
        c.weight = approach(c.weight, c.target, kFadeRate, wall_dt);
    }
    circles_.erase(std::remove_if(circles_.begin(), circles_.end(),
                                  [&](const Circle& c) {
                                      return c.figure != figure_ && c.target == 0.0f && c.weight < 1e-3f;
                                  }),
                   circles_.end());
    refresh_curve();
}

void EpicycleSystem::refresh_curve() {
    // Rotate each circle's phasor sample by sample (double precision keeps
    // the 1024 small rotations from drifting).
    std::vector<std::complex<double>>& z = curve_sum_;
    z.assign(kCurveSamples, {0.0, 0.0});
    double sum = 0.0;
    for (const Circle& c : circles_) {
        const double r = radius(c);
        if (r < 1e-6) continue;
        sum += r;
        std::complex<double>       p    = std::polar(r, static_cast<double>(c.phase));
        const std::complex<double> step = std::polar(1.0, c.freq * kTwoPi / kCurveSamples);
        for (int s = 0; s < kCurveSamples; ++s) {
            z[static_cast<std::size_t>(s)] += p;
            p *= step;
        }
    }
    for (int s = 0; s < kCurveSamples; ++s) {
        const auto& v = z[static_cast<std::size_t>(s)];
        curve_[static_cast<std::size_t>(s)] = {static_cast<float>(v.real()), static_cast<float>(v.imag())};
    }
    extent_ = std::max(static_cast<float>(sum), 1e-3f);
}

EpicycleSystem::Complex EpicycleSystem::pen_at(double theta) const {
    double x = 0.0, y = 0.0;
    for (const Circle& c : circles_) {
        const double r = radius(c);
        if (r < 1e-6) continue;
        const double a = c.freq * theta + c.phase;
        x += r * std::cos(a);
        y += r * std::sin(a);
    }
    return {static_cast<float>(x), static_cast<float>(y)};
}

void EpicycleSystem::chain(std::vector<Complex>& joints, std::vector<float>& radii, std::vector<int>& slots) const {
    joints.clear();
    radii.clear();
    slots.clear();
    Complex at {0.0f, 0.0f};
    joints.push_back(at);
    for (const Circle& c : circles_) {
        const float r = radius(c);
        if (r < 1e-4f * extent_) continue;
        const double a = c.freq * theta_ + c.phase;
        radii.push_back(r);
        slots.push_back(c.slot);
        at += Complex {static_cast<float>(r * std::cos(a)), static_cast<float>(r * std::sin(a))};
        joints.push_back(at);
    }
}

void EpicycleSystem::advance(float turns) {
    turns = std::clamp(turns, 0.0f, 0.25f);
    const double step   = kTwoPi / kSamplesPerTurn;
    const double target = theta_ + kTwoPi * turns;
    while (next_sample_ <= target) {
        push_trail(pen_at(next_sample_));
        next_sample_ += step;
    }
    theta_ = target;
    // The curve repeats every turn, so keep the angles small.
    if (theta_ >= kTwoPi) {
        theta_       -= kTwoPi;
        next_sample_ -= kTwoPi;
    }
}

void EpicycleSystem::push_trail(const Complex& z) {
    trail_[trail_head_] = z;
    trail_head_         = (trail_head_ + 1) % kTrailCapacity;
    trail_count_        = std::min<std::size_t>(trail_count_ + 1, kTrailCapacity);
}

EpicycleSystem::Complex EpicycleSystem::trail_point(std::size_t i) const {
    const std::size_t start = trail_count_ < static_cast<std::size_t>(kTrailCapacity) ? 0 : trail_head_;
    return trail_[(start + i) % kTrailCapacity];
}

} // namespace sonividens::render

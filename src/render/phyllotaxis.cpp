#include "render/phyllotaxis.hpp"

#include <algorithm>
#include <cmath>

namespace sonividens::render {
namespace {

constexpr double kTwoPi = 6.28318530717958647692;
constexpr double kPhi   = 1.61803398874989484820;

} // namespace

float Phyllotaxis::divergence(int family) {
    family = std::clamp(family, 0, kFamilies - 1);
    return static_cast<float>(kTwoPi / (static_cast<double>(family + 2) + 1.0 / kPhi));
}

int Phyllotaxis::spiral_count(int family, int index) {
    family = std::clamp(family, 0, kFamilies - 1);
    int a = 1, b = family + 2;  // the sequence's first two counts
    if (index <= 0) return a;
    for (int i = 1; i < index && b < (1 << 28); ++i) {
        const int c = a + b;
        a = b;
        b = c;
    }
    return b;
}

int Phyllotaxis::spirals_near(int family, float count) {
    int best = spiral_count(family, 0);
    for (int i = 1;; ++i) {
        const int c = spiral_count(family, i);
        if (std::fabs(static_cast<float>(c) - count) < std::fabs(static_cast<float>(best) - count)) best = c;
        if (static_cast<float>(c) > count || c >= (1 << 28)) return best;
    }
}

int Phyllotaxis::spiral_rank(int family, int count, std::int64_t id) {
    if (count <= 1) return 0;
    // count is a convergent denominator of divergence / 2 pi: the start
    // angles of the `count` spirals, j * divergence for j = 0 .. count - 1,
    // sit almost exactly on the multiples of 2 pi / count, at j * step.
    const auto step = static_cast<std::int64_t>(
        std::lround(static_cast<double>(count) * static_cast<double>(divergence(family)) / kTwoPi));
    const std::int64_t j = ((id % count) + count) % count;
    return static_cast<int>((j * step) % count);
}

Phyllotaxis::Phyllotaxis(int prefill) {
    grow(static_cast<double>(std::clamp(prefill, 0, kMaxSeeds)));
}

void Phyllotaxis::set_family(int family) {
    family_now_ = std::clamp(family, 0, kFamilies - 1);
}

void Phyllotaxis::grow(double births) {
    if (births <= 0.0) return;
    phase_ += births;
    const auto due = static_cast<std::int64_t>(std::floor(phase_));
    // After a long gap only the newest kCapacity births matter.
    const double step = static_cast<double>(divergence(family_now_));
    if (due - newest_ > kCapacity) {
        const std::int64_t skip = due - newest_ - kCapacity;
        next_angle_ = std::fmod(next_angle_ + static_cast<double>(skip) * step, kTwoPi);
        newest_ += skip;
    }
    while (newest_ < due) {
        ++newest_;
        angle_[slot(newest_)]  = static_cast<float>(next_angle_);
        family_[slot(newest_)] = static_cast<std::uint8_t>(family_now_);
        // Kept within one turn, so the angle never loses precision.
        next_angle_ = std::fmod(next_angle_ + step, kTwoPi);
    }
}

int Phyllotaxis::count() const {
    return static_cast<int>(std::min<std::int64_t>(newest_ + 1, kCapacity));
}

float Phyllotaxis::age(int rank) const {
    return static_cast<float>(phase_ - static_cast<double>(id(rank)));
}

float Phyllotaxis::angle(int rank) const {
    return angle_[slot(id(rank))];
}

int Phyllotaxis::family_of(int rank) const {
    return family_[slot(id(rank))];
}

void Phyllotaxis::position(float age, float angle, float twist, float spin, float& x, float& y) {
    const float r = std::sqrt(std::max(age, 0.0f));
    const float a = angle + twist * age + spin;
    x             = r * std::cos(a);
    y             = r * std::sin(a);
}

} // namespace sonividens::render

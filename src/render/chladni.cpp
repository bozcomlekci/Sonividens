#include "render/chladni.hpp"

#include <algorithm>
#include <cmath>

namespace sonividens::render {
namespace {

constexpr float kPi = 3.14159265358979f;

// cos(k a) and sin(k a) for k = 0 .. kMaxOrder, from one cos and sin by the
// Chebyshev recurrence: f(k a) = 2 cos(a) f((k - 1) a) - f((k - 2) a).
struct Harmonics {
    float c[ChladniPlate::kMaxOrder + 1];
    float s[ChladniPlate::kMaxOrder + 1];
    explicit Harmonics(float a) {
        const float c1 = std::cos(a);
        c[0] = 1.0f;
        s[0] = 0.0f;
        c[1] = c1;
        s[1] = std::sin(a);
        for (int k = 2; k <= ChladniPlate::kMaxOrder; ++k) {
            c[k] = 2.0f * c1 * c[k - 1] - c[k - 2];
            s[k] = 2.0f * c1 * s[k - 1] - s[k - 2];
        }
    }
};

// Z of `mode` from the harmonics of pi u and pi v, with dZ/dx and dZ/dy
// (u = (x + 1) / 2, so d/dx = d/du / 2).
float mode_at(const ChladniMode& mode, const Harmonics& hu, const Harmonics& hv, float& dx, float& dy) {
    const int   n = mode.n, m = mode.m;
    const float s = mode.sign;
    const float fn = static_cast<float>(n), fm = static_cast<float>(m);
    dx = -0.5f * kPi * (fn * hu.s[n] * hv.c[m] + s * fm * hu.s[m] * hv.c[n]);
    dy = -0.5f * kPi * (fm * hu.c[n] * hv.s[m] + s * fn * hu.c[m] * hv.s[n]);
    return hu.c[n] * hv.c[m] + s * hu.c[m] * hv.c[n];
}

// Folds a coordinate that left the plate back onto it.
float reflect(float v) {
    if (v > 1.0f) v = 2.0f - v;
    if (v < -1.0f) v = -2.0f - v;
    return std::clamp(v, -1.0f, 1.0f);
}

} // namespace

ChladniPlate::ChladniPlate(int grains, std::uint32_t seed)
    : state_(seed != 0u ? seed : 1u) {
    set_grain_count(grains);
}

const std::vector<ChladniMode>& ChladniPlate::modes() {
    static const std::vector<ChladniMode> list = [] {
        std::vector<ChladniMode> v = {
            {3, 2, -1.0f}, {3, 2, 1.0f}, {4, 1, -1.0f}, {4, 1, 1.0f}, {4, 2, 1.0f}, {5, 2, -1.0f},
            {5, 2, 1.0f},  {5, 3, 1.0f}, {6, 1, 1.0f},  {6, 2, 1.0f}, {6, 3, -1.0f}, {6, 3, 1.0f},
            {6, 4, 1.0f},  {7, 2, -1.0f}, {7, 2, 1.0f}, {7, 3, 1.0f}, {7, 4, -1.0f}, {7, 4, 1.0f},
            {8, 2, 1.0f},  {8, 3, -1.0f}, {8, 3, 1.0f}, {7, 5, 1.0f}, {8, 4, -1.0f}, {8, 4, 1.0f},
            {9, 2, -1.0f}, {9, 2, 1.0f}, {8, 5, -1.0f}, {8, 5, 1.0f}, {9, 4, 1.0f}, {8, 6, 1.0f},
            {9, 5, 1.0f},  {9, 6, -1.0f}, {9, 7, 1.0f},
        };
        std::stable_sort(v.begin(), v.end(), [](const ChladniMode& a, const ChladniMode& b) {
            return a.n * a.n + a.m * a.m < b.n * b.n + b.m * b.m;
        });
        return v;
    }();
    return list;
}

float ChladniPlate::displacement(const ChladniMode& mode, float x, float y, float& dx, float& dy) {
    const Harmonics hu(0.5f * kPi * (x + 1.0f));
    const Harmonics hv(0.5f * kPi * (y + 1.0f));
    return mode_at(mode, hu, hv, dx, dy);
}

void ChladniPlate::set_mode(int index, float seconds) {
    index = std::clamp(index, 0, static_cast<int>(modes().size()) - 1);
    if (index == to_) return;
    // A glide that is still under way restarts from wherever the sand is
    // headed now; the blend jumps a little, but the sand does not.
    from_  = to_;
    to_    = index;
    glide_ = seconds > 0.0f ? 0.0f : 1.0f;
    rate_  = seconds > 0.0f ? 1.0f / seconds : 1.0f;
}

float ChladniPlate::field(float x, float y, float& dx, float& dy) const {
    const Harmonics hu(0.5f * kPi * (x + 1.0f));
    const Harmonics hv(0.5f * kPi * (y + 1.0f));
    const auto& list = modes();
    float       z    = mode_at(list[static_cast<std::size_t>(to_)], hu, hv, dx, dy);
    if (glide_ < 1.0f) {
        // Smoothstep, so the lines start and stop moving gently.
        const float w = glide_ * glide_ * (3.0f - 2.0f * glide_);
        float       fx = 0.0f, fy = 0.0f;
        const float f  = mode_at(list[static_cast<std::size_t>(from_)], hu, hv, fx, fy);
        z  = f + (z - f) * w;
        dx = fx + (dx - fx) * w;
        dy = fy + (dy - fy) * w;
    }
    return z;
}

void ChladniPlate::advance(float seconds, float shake, float floor) {
    px_ = x_;
    py_ = y_;
    if (seconds <= 0.0f) return;
    const int   steps = std::max(1, static_cast<int>(std::ceil(seconds / kMaxStep)));
    const float h     = seconds / static_cast<float>(steps);
    // A uniform -1..1 has variance 1/3: sqrt(3) makes each hop's spread
    // kHop sqrt(h) per unit of motion, like a random walk.
    const float hop = std::max(shake, 0.0f) * kHop * std::sqrt(3.0f * h);
    floor           = std::max(floor, 0.0f);

    for (int s = 0; s < steps; ++s) {
        glide_ = std::min(1.0f, glide_ + rate_ * h);
        for (std::size_t i = 0; i < x_.size(); ++i) {
            float       gx = 0.0f, gy = 0.0f;
            const float z  = field(x_[i], y_[i], gx, gy);
            const float a  = 0.5f * std::fabs(z);
            motion_[i]     = a;
            // Down the slope of Z^2 toward the node, but never more than
            // half the way there (about |Z| / |grad Z|), so the sand cannot
            // overshoot a line on the finest modes.
            const float g2    = gx * gx + gy * gy;
            const float drift = std::min(kDrift * h, 0.5f / std::max(g2, 1e-6f));
            const float jump  = hop * (a + floor);
            x_[i] = reflect(x_[i] - drift * z * gx + jump * uniform());
            y_[i] = reflect(y_[i] - drift * z * gy + jump * uniform());
        }
    }
}

void ChladniPlate::set_grain_count(int count) {
    count = std::clamp(count, 0, kMaxGrains);
    const auto old = x_.size();
    const auto n   = static_cast<std::size_t>(count);
    x_.resize(n);
    y_.resize(n);
    for (std::size_t i = old; i < n; ++i) {
        x_[i] = uniform();
        y_[i] = uniform();
    }
    px_.resize(n);
    py_.resize(n);
    for (std::size_t i = old; i < n; ++i) {
        px_[i] = x_[i];
        py_[i] = y_[i];
    }
    motion_.resize(n, 1.0f);
}

float ChladniPlate::unrest() const {
    if (motion_.empty()) return 0.0f;
    double sum = 0.0;
    for (const float a : motion_) sum += a;
    return static_cast<float>(sum / static_cast<double>(motion_.size()));
}

float ChladniPlate::uniform() {
    // xorshift32: fast, and the same on every platform.
    state_ ^= state_ << 13;
    state_ ^= state_ >> 17;
    state_ ^= state_ << 5;
    return static_cast<float>(state_ >> 8) * (2.0f / 16777216.0f) - 1.0f;
}

} // namespace sonividens::render

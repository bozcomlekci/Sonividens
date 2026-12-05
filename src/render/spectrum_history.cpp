#include "render/spectrum_history.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace sonividens::render {

SpectrumHistory::SpectrumHistory(unsigned seed)
    : rows_(static_cast<std::size_t>(kRows) * kColumns, 0),
      knots_(static_cast<std::size_t>(kColumns / kNoiseKnots + 2), 0.0f),
      rng_(seed) {
    clear();
}

void SpectrumHistory::clear() {
    const float silence = 0.0f;
    for (int i = 0; i < kRows; ++i) push(&silence, 1, 0.0f);
    pushed_ = 0;
}

int SpectrumHistory::slot(int age) const {
    return ((head_ - age) % kRows + kRows) % kRows;
}

const std::uint8_t* SpectrumHistory::row(int age) const {
    return rows_.data() + static_cast<std::size_t>(slot(age)) * kColumns;
}

float SpectrumHistory::ridge_position(int column) {
    const float x = (static_cast<float>(column) + 0.5f) / static_cast<float>(kColumns) * 2.0f - 1.0f;
    return std::fabs(x) / kRidgeWidth;
}

float SpectrumHistory::bin_at(float r, int count) {
    return std::pow(std::clamp(r, 0.0f, 1.0f), kSpread) * static_cast<float>(count - 1);
}

float SpectrumHistory::profile(const float* bins, int count, int column) {
    const float r = ridge_position(column);
    if (count <= 0 || r >= 1.0f) return 0.0f;
    // Mirrored about the bass, so the ridge is smooth across the middle.
    auto bin = [&](int k) { return bins[std::min(std::abs(k), count - 1)]; };
    const float b  = bin_at(r, count);
    const int   i  = static_cast<int>(b);
    const float t  = b - static_cast<float>(i);
    const float p0 = bin(i - 1), p1 = bin(i), p2 = bin(i + 1), p3 = bin(i + 2);
    float       v  = 0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t +
                            (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t);
    // Kept between the two bins it joins: an unclamped spline overshoots
    // beside a plateau, which would put a dip in the middle of a bass peak.
    v = std::clamp(v, std::min(p1, p2), std::max(p1, p2));
    return std::pow(std::clamp(v, 0.0f, 1.0f), kCompress) * (1.0f - r * r);
}

void SpectrumHistory::push(const float* bins, int count, float jitter) {
    head_ = (head_ + 1) % kRows;
    ++pushed_;
    jitter = std::clamp(jitter, 0.0f, 1.0f);

    std::uniform_real_distribution<float> unit(0.0f, 1.0f);
    for (float& k : knots_) k = unit(rng_);

    const float   cut = kMinCut + (kMaxCut - kMinCut) * jitter;
    std::uint8_t* out = rows_.data() + static_cast<std::size_t>(head_) * kColumns;
    for (int c = 0; c < kColumns; ++c) {
        // Smooth noise (0..1): knots every kNoiseKnots columns, eased between.
        const int   k = c / kNoiseKnots;
        float       f = static_cast<float>(c % kNoiseKnots) / static_cast<float>(kNoiseKnots);
        f             = f * f * (3.0f - 2.0f * f);
        const float n = knots_[static_cast<std::size_t>(k)] * (1.0f - f) + knots_[static_cast<std::size_t>(k + 1)] * f;
        const float h = profile(bins, count, c) * (1.0f - cut + cut * n) + kMarginNoise * n;
        out[c]        = static_cast<std::uint8_t>(std::clamp(h, 0.0f, 1.0f) * 255.0f + 0.5f);
    }
}

} // namespace sonividens::render

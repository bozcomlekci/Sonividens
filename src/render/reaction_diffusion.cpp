#include "render/reaction_diffusion.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

#if defined(_MSC_VER) || defined(__GNUC__) || defined(__clang__)
#define SONIVIDENS_RESTRICT __restrict
#else
#define SONIVIDENS_RESTRICT
#endif

namespace sonividens::render {
namespace {

// One row of one iteration. `a` and `b` point at the row's first cell, and
// `s` is the row stride. The grids never overlap; the restrict parameters
// say so, which lets the compiler vectorize the loop.
void step_row(const float* SONIVIDENS_RESTRICT a, const float* SONIVIDENS_RESTRICT b,
              float* SONIVIDENS_RESTRICT na, float* SONIVIDENS_RESTRICT nb, std::ptrdiff_t s, int w,
              float feed, float removal) {
    const float* au = a - s;  // the rows above and below
    const float* ad = a + s;
    const float* bu = b - s;
    const float* bd = b + s;
    for (int x = 0; x < w; ++x) {
        const float la = -a[x] + 0.2f * (a[x - 1] + a[x + 1] + au[x] + ad[x]) +
                         0.05f * (au[x - 1] + au[x + 1] + ad[x - 1] + ad[x + 1]);
        const float lb = -b[x] + 0.2f * (b[x - 1] + b[x + 1] + bu[x] + bd[x]) +
                         0.05f * (bu[x - 1] + bu[x + 1] + bd[x - 1] + bd[x + 1]);
        const float abb = a[x] * b[x] * b[x];
        float va = a[x] + GrayScott::kDiffuseA * la - abb + feed * (1.0f - a[x]);
        va       = va < 0.0f ? 0.0f : va;
        na[x]    = va > 1.0f ? 1.0f : va;
        // B decays toward zero away from the pattern. Flush the tail, or it
        // sinks into denormal floats, which are many times slower to
        // compute with.
        float vb = b[x] + GrayScott::kDiffuseB * lb + abb - removal * b[x];
        vb       = vb > 1.0f ? 1.0f : vb;
        nb[x]    = vb > GrayScott::kFlush ? vb : 0.0f;
    }
}

} // namespace

GrayScottRates regime_rates(float s) {
    s = std::clamp(s, 0.0f, 1.0f);
    // Feed rises from spots (0.030) to coral (0.0545); kill bulges up by
    // 0.001 midway, which keeps the worms from merging into blobs.
    return {0.030f + 0.0245f * s, 0.062f + 0.001f * std::sin(3.14159265f * s)};
}

GrayScott::GrayScott(int width, int height)
    : w_(std::max(width, 2)), h_(std::max(height, 2)) {
    const auto cells = static_cast<std::size_t>((w_ + 2) * (h_ + 2));
    a_.assign(cells, 1.0f);
    b_.assign(cells, 0.0f);
    na_ = a_;
    nb_ = b_;
}

void GrayScott::clear() {
    std::fill(a_.begin(), a_.end(), 1.0f);
    std::fill(b_.begin(), b_.end(), 0.0f);
}

void GrayScott::set_rates(float feed, float kill) {
    feed_ = std::clamp(feed, kMinFeed, kMaxFeed);
    kill_ = std::clamp(kill, kMinKill, kMaxKill);
}

void GrayScott::fill_border(std::vector<float>& grid) const {
    const int stride = w_ + 2;
    for (int x = 0; x < w_; ++x) {
        grid[static_cast<std::size_t>(x + 1)]                        = grid[static_cast<std::size_t>(index(x, 0))];
        grid[static_cast<std::size_t>((h_ + 1) * stride + x + 1)]    = grid[static_cast<std::size_t>(index(x, h_ - 1))];
    }
    for (int y = -1; y <= h_; ++y) {
        const int row = (y + 1) * stride;
        grid[static_cast<std::size_t>(row)]          = grid[static_cast<std::size_t>(row + 1)];
        grid[static_cast<std::size_t>(row + w_ + 1)] = grid[static_cast<std::size_t>(row + w_)];
    }
}

void GrayScott::step(int iterations) {
    const std::ptrdiff_t s = w_ + 2;
    const float          f = feed_;
    const float          r = feed_ + kill_;
    for (int it = 0; it < iterations; ++it) {
        fill_border(a_);
        fill_border(b_);
        for (int y = 0; y < h_; ++y) {
            const auto row = static_cast<std::size_t>(index(0, y));
            step_row(a_.data() + row, b_.data() + row, na_.data() + row, nb_.data() + row, s, w_, f, r);
        }
        a_.swap(na_);
        b_.swap(nb_);
    }
}

float GrayScott::sample(const std::vector<float>& grid, float x, float y) const {
    x = std::clamp(x, 0.0f, static_cast<float>(w_ - 1));
    y = std::clamp(y, 0.0f, static_cast<float>(h_ - 1));
    const int   x0 = std::min(static_cast<int>(x), w_ - 2);
    const int   y0 = std::min(static_cast<int>(y), h_ - 2);
    const float fx = x - static_cast<float>(x0);
    const float fy = y - static_cast<float>(y0);
    const float* p = grid.data() + index(x0, y0);
    const std::ptrdiff_t s = w_ + 2;
    return (p[0] * (1.0f - fx) + p[1] * fx) * (1.0f - fy) + (p[s] * (1.0f - fx) + p[s + 1] * fx) * fy;
}

void GrayScott::advect(float zoom, float turn) {
    zoom = std::max(zoom, 1e-3f);
    const float cx = 0.5f * static_cast<float>(w_ - 1);
    const float cy = 0.5f * static_cast<float>(h_ - 1);
    const float c  = std::cos(turn) / zoom;
    const float sn = std::sin(turn) / zoom;
    for (int y = 0; y < h_; ++y) {
        const float dy = static_cast<float>(y) - cy;
        for (int x = 0; x < w_; ++x) {
            const float dx = static_cast<float>(x) - cx;
            // Turned back by `turn`: rotate (dx, dy) by -turn.
            const float sx = cx + c * dx + sn * dy;
            const float sy = cy - sn * dx + c * dy;
            const auto  i  = static_cast<std::size_t>(index(x, y));
            na_[i] = sample(a_, sx, sy);
            nb_[i] = sample(b_, sx, sy);
        }
    }
    a_.swap(na_);
    b_.swap(nb_);
}

void GrayScott::drop(float x, float y, float radius) {
    radius = std::max(radius, 0.5f);
    const int x0 = std::max(0, static_cast<int>(std::floor(x - radius - 1.0f)));
    const int x1 = std::min(w_ - 1, static_cast<int>(std::ceil(x + radius + 1.0f)));
    const int y0 = std::max(0, static_cast<int>(std::floor(y - radius - 1.0f)));
    const int y1 = std::min(h_ - 1, static_cast<int>(std::ceil(y + radius + 1.0f)));
    for (int j = y0; j <= y1; ++j) {
        for (int i = x0; i <= x1; ++i) {
            const float d = std::hypot(static_cast<float>(i) - x, static_cast<float>(j) - y);
            const float w = std::clamp(radius + 0.5f - d, 0.0f, 1.0f);  // soft rim one cell wide
            if (w <= 0.0f) continue;
            const auto k = static_cast<std::size_t>(index(i, j));
            b_[k] = std::max(b_[k], 0.9f * w);
            a_[k] = std::min(a_[k], 1.0f - 0.5f * w);
        }
    }
}

void GrayScott::set(int x, int y, float a, float b) {
    const auto k = static_cast<std::size_t>(index(x, y));
    a_[k] = std::clamp(a, 0.0f, 1.0f);
    b_[k] = std::clamp(b, 0.0f, 1.0f);
}

double GrayScott::mean_a() const {
    double sum = 0.0;
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) sum += a(x, y);
    return sum / (static_cast<double>(w_) * h_);
}

double GrayScott::mean_b() const {
    double sum = 0.0;
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) sum += b(x, y);
    return sum / (static_cast<double>(w_) * h_);
}

double GrayScott::coverage(float threshold) const {
    long n = 0;
    for (int y = 0; y < h_; ++y)
        for (int x = 0; x < w_; ++x) n += b(x, y) > threshold ? 1 : 0;
    return static_cast<double>(n) / (static_cast<double>(w_) * h_);
}

void GrayScott::to_bytes(std::vector<std::uint8_t>& out) const {
    out.resize(static_cast<std::size_t>(w_) * static_cast<std::size_t>(h_));
    const float scale = 255.0f / kDisplayMax;
    std::size_t k     = 0;
    for (int y = 0; y < h_; ++y) {
        const float* row = b_.data() + index(0, y);
        for (int x = 0; x < w_; ++x) {
            out[k++] = static_cast<std::uint8_t>(std::clamp(row[x] * scale + 0.5f, 0.0f, 255.0f));
        }
    }
}

} // namespace sonividens::render

// src/tests/pattern_visuals_test.cpp
// Offline checks for the pattern visuals' simulations (portable, no GL):
// Gray-Scott reaction-diffusion and the spectrum ridgeline's history.
#include "render/reaction_diffusion.hpp"
#include "render/spectrum_history.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <vector>

using sonividens::render::GrayScott;
using sonividens::render::GrayScottRates;
using sonividens::render::regime_rates;
using sonividens::render::SpectrumHistory;

namespace {

int failures = 0;

void check(bool ok, const char* what, const char* detail = "") {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s %s\n", what, detail);
        ++failures;
    }
}

// A grid seeded with soft drops of B at random places, as the visual does.
GrayScott seeded(int w, int h, GrayScottRates rates, int drops, unsigned seed) {
    GrayScott g(w, h);
    g.set_rates(rates.feed, rates.kill);
    std::mt19937                          rng(seed);
    std::uniform_real_distribution<float> x(0.1f * static_cast<float>(w), 0.9f * static_cast<float>(w));
    std::uniform_real_distribution<float> y(0.1f * static_cast<float>(h), 0.9f * static_cast<float>(h));
    for (int i = 0; i < drops; ++i) {
        const float px = x(rng);
        g.drop(px, y(rng), 3.5f);
    }
    return g;
}

// Runs the pattern the way the visual does at medium bass: 8 iterations,
// then a slight zoom and swirl, `frames` times.
void flow(GrayScott& g, int frames) {
    for (int i = 0; i < frames; ++i) {
        g.step(8);
        g.advect(1.002f, 0.002f);
    }
}

double total(const GrayScott& g) {
    return (g.mean_a() + g.mean_b()) * g.width() * g.height();
}

bool finite_and_in_range(const GrayScott& g) {
    for (int y = 0; y < g.height(); ++y) {
        for (int x = 0; x < g.width(); ++x) {
            const float a = g.a(x, y), b = g.b(x, y);
            if (!std::isfinite(a) || !std::isfinite(b) || a < 0.0f || a > 1.0f || b < 0.0f || b > 1.0f) return false;
        }
    }
    return true;
}

// Sizes of the connected regions (4-neighbour) where B > threshold,
// largest first.
std::vector<int> regions(const GrayScott& g, float threshold) {
    const int         w = g.width(), h = g.height();
    std::vector<char> seen(static_cast<std::size_t>(w) * h, 0);
    std::vector<int>  sizes;
    std::vector<int>  stack;
    for (int start = 0; start < w * h; ++start) {
        if (seen[start] || g.b(start % w, start / w) <= threshold) continue;
        int size = 0;
        stack.push_back(start);
        seen[start] = 1;
        while (!stack.empty()) {
            const int c = stack.back();
            stack.pop_back();
            ++size;
            const int cx = c % w, cy = c / w;
            const int nx[4] = {cx - 1, cx + 1, cx, cx};
            const int ny[4] = {cy, cy, cy - 1, cy + 1};
            for (int k = 0; k < 4; ++k) {
                if (nx[k] < 0 || nx[k] >= w || ny[k] < 0 || ny[k] >= h) continue;
                const int n = ny[k] * w + nx[k];
                if (seen[n] || g.b(nx[k], ny[k]) <= threshold) continue;
                seen[n] = 1;
                stack.push_back(n);
            }
        }
        sizes.push_back(size);
    }
    std::sort(sizes.begin(), sizes.end(), std::greater<int>());
    return sizes;
}

// Centre of mass of B, relative to the grid's centre.
void centroid(const GrayScott& g, double& x, double& y) {
    double sum = 0.0, sx = 0.0, sy = 0.0;
    for (int j = 0; j < g.height(); ++j) {
        for (int i = 0; i < g.width(); ++i) {
            const double b = g.b(i, j);
            sum += b;
            sx += b * i;
            sy += b * j;
        }
    }
    x = sx / sum - 0.5 * (g.width() - 1);
    y = sy / sum - 0.5 * (g.height() - 1);
}

void test_uniform_state_is_steady() {
    GrayScott g(40, 30);
    g.set_rates(0.04f, 0.06f);
    g.step(200);
    check(g.mean_a() == 1.0 && g.mean_b() == 0.0, "all A and no B is a steady state");
}

void test_mass_balance() {
    // With closed edges, diffusion moves A and B around without changing
    // their totals, and the reaction A + 2B -> 3B turns A into B one for
    // one. So one iteration changes the total of A + B by exactly the feed
    // minus the removal: the sum of f (1 - A) - (f + k) B.
    GrayScott   g(48, 36);
    const float f = 0.04f, k = 0.06f;
    g.set_rates(f, k);
    double expected = 0.0;
    for (int y = 0; y < g.height(); ++y) {
        for (int x = 0; x < g.width(); ++x) {
            const float a = 0.5f + 0.3f * std::sin(0.37f * static_cast<float>(x) + 0.11f * static_cast<float>(y));
            const float b = 0.25f + 0.2f * std::cos(0.23f * static_cast<float>(x) - 0.41f * static_cast<float>(y));
            g.set(x, y, a, b);
            expected += f * (1.0 - g.a(x, y)) - (f + k) * g.b(x, y);
        }
    }
    const double before = total(g);
    g.step(1);
    const double change = total(g) - before;
    check(std::fabs(change - expected) < 1e-3 * std::fabs(expected),
          "one iteration changes A + B by the feed minus the removal (diffusion conserves, edges closed)");
}

void test_tail_is_flushed() {
    // A trace of B decays and spreads; once below kFlush it must become
    // exactly zero rather than sink into slow denormal floats.
    GrayScott g(16, 16);
    g.set_rates(0.04f, 0.06f);
    g.set(8, 8, 1.0f, 1e-20f);
    g.step(1);
    check(g.mean_b() == 0.0, "B below kFlush is flushed to zero");
}

void test_rates_clamped() {
    GrayScott g(8, 8);
    g.set_rates(1.0f, 1.0f);
    check(g.feed() == GrayScott::kMaxFeed && g.kill() == GrayScott::kMaxKill, "rates are clamped from above");
    g.set_rates(-1.0f, -1.0f);
    check(g.feed() == GrayScott::kMinFeed && g.kill() == GrayScott::kMinKill, "rates are clamped from below");
}

void test_band_stays_bounded() {
    // Every corner of the allowed band: the explicit step must stay finite
    // and within 0..1 (outside the band, some rates blow up).
    const float feeds[] = {GrayScott::kMinFeed, GrayScott::kMaxFeed};
    const float kills[] = {GrayScott::kMinKill, GrayScott::kMaxKill};
    for (const float f : feeds) {
        for (const float k : kills) {
            GrayScott g = seeded(64, 48, {f, k}, 10, 3u);
            flow(g, 200);
            check(finite_and_in_range(g), "A and B stay finite and within 0..1 across the band");
        }
    }
}

void test_drop_and_bytes() {
    GrayScott g(32, 20);
    g.drop(10.0f, 8.0f, 3.0f);
    check(g.b(10, 8) >= 0.89f && g.a(10, 8) <= 0.51f, "a drop seeds B and uses up A at its centre");
    check(g.b(25, 8) == 0.0f && g.a(25, 8) == 1.0f, "a drop leaves the cells outside it alone");

    g.set(3, 2, 1.0f, GrayScott::kDisplayMax);
    std::vector<std::uint8_t> bytes;
    g.to_bytes(bytes);
    check(bytes.size() == 32u * 20u, "to_bytes gives one byte per cell");
    check(bytes[2 * 32 + 3] == 255, "B at kDisplayMax maps to 255");
    check(bytes[0] == 0, "no B maps to 0");
    check(bytes[8 * 32 + 10] == 255 && bytes[8 * 32 + 25] == 0, "to_bytes is row by row from y = 0");
}

void test_advect_identity() {
    GrayScott g = seeded(64, 36, regime_rates(0.5f), 12, 7u);
    flow(g, 40);
    std::vector<float> before;
    for (int y = 0; y < g.height(); ++y)
        for (int x = 0; x < g.width(); ++x) before.push_back(g.b(x, y));
    g.advect(1.0f, 0.0f);
    float worst = 0.0f;
    for (int y = 0, k = 0; y < g.height(); ++y)
        for (int x = 0; x < g.width(); ++x, ++k) worst = std::max(worst, std::fabs(g.b(x, y) - before[static_cast<std::size_t>(k)]));
    check(worst < 1e-6f, "advect with no zoom and no turn leaves the field alone");
}

void test_advect_zoom_and_turn() {
    // A blob 20 cells right of the centre. Zooming moves it outward along
    // its ray; turning moves it counter-clockwise (toward +y) round the
    // centre.
    GrayScott zoomed(101, 101);
    zoomed.drop(70.0f, 50.0f, 3.0f);
    for (int i = 0; i < 10; ++i) zoomed.advect(1.02f, 0.0f);
    double x = 0.0, y = 0.0;
    centroid(zoomed, x, y);
    check(std::fabs(x - 20.0 * std::pow(1.02, 10)) < 0.3 && std::fabs(y) < 0.1, "zoom moves the pattern outward");

    GrayScott turned(101, 101);
    turned.drop(70.0f, 50.0f, 3.0f);
    for (int i = 0; i < 10; ++i) turned.advect(1.0f, 0.05f);
    centroid(turned, x, y);
    check(std::fabs(std::atan2(y, x) - 0.5) < 0.01 && std::fabs(std::hypot(x, y) - 20.0) < 0.3,
          "turn moves the pattern counter-clockwise round the centre");
}

void test_regime_path() {
    // Along the whole path the pattern stays alive: it neither dies out
    // nor floods the grid.
    for (const float s : {0.0f, 0.25f, 0.5f, 0.65f, 0.75f, 1.0f}) {
        GrayScott g = seeded(128, 72, regime_rates(s), 16, 11u);
        flow(g, 300);
        const double cover = g.coverage(0.2f);
        char         detail[48];
        std::snprintf(detail, sizeof detail, "(s = %.2f: coverage %.2f)", static_cast<double>(s), cover);
        check(cover > 0.08 && cover < 0.75, "the pattern stays alive along the regime path", detail);
        check(finite_and_in_range(g), "A and B stay finite and within 0..1 along the regime path", detail);
    }
    check(regime_rates(-1.0f).feed == regime_rates(0.0f).feed && regime_rates(2.0f).feed == regime_rates(1.0f).feed,
          "regime_rates clamps s to 0..1");
}

void test_regimes_differ() {
    // Quiet: spots, many small separate blobs. Loud: coral, one connected
    // labyrinth holding most of the pattern.
    GrayScott spots = seeded(128, 72, regime_rates(0.0f), 16, 5u);
    GrayScott coral = seeded(128, 72, regime_rates(1.0f), 16, 5u);
    flow(spots, 300);
    flow(coral, 300);
    const std::vector<int> rs = regions(spots, 0.2f);
    const std::vector<int> rc = regions(coral, 0.2f);
    const double           spots_cells = spots.coverage(0.2f) * 128 * 72;
    const double           coral_cells = coral.coverage(0.2f) * 128 * 72;
    check(rs.size() >= 12 && rs.front() < 0.2 * spots_cells, "quiet: spots, many small separate blobs");
    check(!rc.empty() && rc.front() > 0.5 * coral_cells, "loud: coral, one labyrinth holding most of the pattern");
    check(coral_cells > 1.4 * spots_cells, "coral covers more of the grid than spots");
}

// --- spectrum history ---

constexpr int kBins = 32;
constexpr int kCols = SpectrumHistory::kColumns;

void test_history_ring() {
    SpectrumHistory h(3u);
    check(h.pushed() == 0, "a new history has no rows pushed");
    std::vector<bool> seen(SpectrumHistory::kRows, false);
    for (int age = 0; age < SpectrumHistory::kRows; ++age) seen[static_cast<std::size_t>(h.slot(age))] = true;
    check(std::all_of(seen.begin(), seen.end(), [](bool b) { return b; }), "the ring uses every slot once");

    // Rows of rising loudness: the newest is the loudest. (Whole rows are
    // compared, so the noise averages out.)
    for (int i = 1; i <= 5; ++i) {
        const std::vector<float> bins(kBins, 0.15f * static_cast<float>(i));
        h.push(bins.data(), kBins, 0.0f);
    }
    check(h.pushed() == 5, "pushed() counts the rows");
    auto sum = [&](int age) {
        int s = 0;
        for (int c = 0; c < kCols; ++c) s += h.row(age)[c];
        return s;
    };
    for (int age = 0; age < 4; ++age) check(sum(age) > sum(age + 1), "row(0) is the newest, older rows follow");
    check(h.row(0) == h.data() + static_cast<std::size_t>(h.slot(0)) * kCols, "row(age) is the slot's texture row");
}

void test_history_starts_flat() {
    SpectrumHistory h(5u);
    int worst = 0;
    for (int i = 0; i < SpectrumHistory::kRows * kCols; ++i) worst = std::max(worst, static_cast<int>(h.data()[i]));
    check(worst <= static_cast<int>(SpectrumHistory::kMarginNoise * 255.0f + 1.0f), "a new history is flat but for faint noise");
}

void test_profile_shape() {
    // A constant spectrum: the spline reproduces it exactly, so the ridge is
    // the compressed level under the envelope.
    const std::vector<float> flat(kBins, 0.5f);
    float worst = 0.0f;
    for (int c = 0; c < kCols; ++c) {
        const float r    = SpectrumHistory::ridge_position(c);
        const float want = r >= 1.0f ? 0.0f : std::pow(0.5f, SpectrumHistory::kCompress) * (1.0f - r * r);
        worst            = std::max(worst, std::fabs(SpectrumHistory::profile(flat.data(), kBins, c) - want));
    }
    check(worst < 1e-5f, "a constant spectrum gives the compressed level under the envelope");

    // Bass only: one peak in the middle. A high band only: a pair of peaks
    // toward the ends, symmetric, and nothing in the middle.
    std::vector<float> bass(kBins, 0.0f), high(kBins, 0.0f);
    bass[0] = bass[1] = 0.9f;
    high[24] = 0.9f;
    bool symmetric = true;
    int  peak_bass = 0, peak_high = 0;
    for (int c = 0; c < kCols; ++c) {
        for (const auto* bins : {&bass, &high}) {
            if (std::fabs(SpectrumHistory::profile(bins->data(), kBins, c) -
                          SpectrumHistory::profile(bins->data(), kBins, kCols - 1 - c)) > 1e-6f) symmetric = false;
        }
        if (SpectrumHistory::profile(bass.data(), kBins, c) > SpectrumHistory::profile(bass.data(), kBins, peak_bass)) peak_bass = c;
        if (SpectrumHistory::profile(high.data(), kBins, c) > SpectrumHistory::profile(high.data(), kBins, peak_high)) peak_high = c;
    }
    check(symmetric, "the ridge mirrors the spectrum about the middle");
    check(std::abs(peak_bass - (kCols / 2 - 1)) <= 1, "the bass peaks in the middle");
    const float r_high = SpectrumHistory::ridge_position(peak_high);
    check(std::fabs(SpectrumHistory::bin_at(r_high, kBins) - 24.0f) < 0.6f, "a high band peaks where its bin sits");
    check(SpectrumHistory::profile(high.data(), kBins, kCols / 2) < 1e-6f, "a high band leaves the middle flat");

    // A falling spectrum makes a rounded peak, with no cusp in the middle:
    // there the slope falls toward zero, as on a parabola, where the slopes
    // half a column and one and a half columns from the top are 1 : 3.
    std::vector<float> falling(kBins);
    for (int b = 0; b < kBins; ++b) falling[static_cast<std::size_t>(b)] = 0.9f * std::exp(-0.35f * static_cast<float>(b));
    auto at = [&](int c) { return SpectrumHistory::profile(falling.data(), kBins, c); };
    const float near = at(kCols / 2 - 1) - at(kCols / 2 - 2);
    const float next = at(kCols / 2 - 2) - at(kCols / 2 - 3);
    check(near > 0.0f && near < 0.5f * next, "the ridge is smooth across the middle (the spectrum is mirrored, not clamped)");

    // The margins stay flat whatever the spectrum.
    const std::vector<float> loud(kBins, 1.0f);
    bool margins = true;
    for (int c = 0; c < kCols; ++c) {
        if (SpectrumHistory::ridge_position(c) >= 1.0f && SpectrumHistory::profile(loud.data(), kBins, c) != 0.0f) margins = false;
    }
    check(margins, "the margins stay flat");
    check(SpectrumHistory::bin_at(0.0f, kBins) == 0.0f && SpectrumHistory::bin_at(1.0f, kBins) == static_cast<float>(kBins - 1),
          "the bins run from the middle to the ridge's ends");
    check(SpectrumHistory::bin_at(0.5f, kBins) < 0.5f * static_cast<float>(kBins - 1), "the low bins get more width");
}

void test_noise_bounds() {
    // The noise only ever cuts into the ridge, by at most the jitter's cut,
    // and adds at most kMarginNoise.
    std::vector<float> bins(kBins);
    for (int b = 0; b < kBins; ++b) bins[static_cast<std::size_t>(b)] = 0.8f * std::exp(-0.12f * static_cast<float>(b));
    for (const float jitter : {0.0f, 0.5f, 1.0f}) {
        SpectrumHistory h(9u);
        const float     cut = SpectrumHistory::kMinCut + (SpectrumHistory::kMaxCut - SpectrumHistory::kMinCut) * jitter;
        bool            ok  = true;
        float           low = 1.0f;  // the deepest cut seen, as a share of the ridge
        for (int k = 0; k < 20; ++k) {
            h.push(bins.data(), kBins, jitter);
            for (int c = 0; c < kCols; ++c) {
                const float p = SpectrumHistory::profile(bins.data(), kBins, c);
                const float v = static_cast<float>(h.row(0)[c]) / 255.0f;
                if (v < p * (1.0f - cut) - 0.003f || v > p + SpectrumHistory::kMarginNoise + 0.003f) ok = false;
                if (p > 0.3f) low = std::min(low, v / p);
            }
        }
        check(ok, "the noise stays within its cut");
        check(low < 1.0f - 0.6f * cut, "the noise cuts deeper with more jitter");
    }
}

} // namespace

int main() {
    test_uniform_state_is_steady();
    test_mass_balance();
    test_tail_is_flushed();
    test_rates_clamped();
    test_band_stays_bounded();
    test_drop_and_bytes();
    test_advect_identity();
    test_advect_zoom_and_turn();
    test_regime_path();
    test_regimes_differ();

    test_history_ring();
    test_history_starts_flat();
    test_profile_shape();
    test_noise_bounds();

    if (failures != 0) {
        std::fprintf(stderr, "pattern visuals tests: %d failure(s)\n", failures);
        return EXIT_FAILURE;
    }
    std::printf("pattern visuals tests: all passed\n");
    return EXIT_SUCCESS;
}

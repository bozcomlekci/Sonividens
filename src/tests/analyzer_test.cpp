// src/tests/analyzer_test.cpp
#include "audio/live_analyzer.hpp"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iterator>
#include <numbers>
#include <random>
#include <vector>

namespace {

constexpr std::uint32_t SR = 48000;

std::vector<float> silence(std::size_t n) { return std::vector<float>(n, 0.0f); }

std::vector<float> sine(float freq_hz, std::size_t n) {
    std::vector<float> v(n);
    for (std::size_t i = 0; i < n; ++i) {
        v[i] = std::sin(2.0f * static_cast<float>(std::numbers::pi)
                             * freq_hz
                             * static_cast<float>(i) / static_cast<float>(SR));
    }
    return v;
}

std::vector<float> pink_noise(std::size_t n, std::uint32_t seed) {
    // Voss-McCartney is overkill for this test; uniform white noise will do.
    std::mt19937 rng(seed);
    std::uniform_real_distribution<float> dist(-0.5f, 0.5f);
    std::vector<float> v(n);
    for (auto& s : v) s = dist(rng);
    return v;
}

sonividens::audio::FeatureFrame run(const std::vector<float>& samples) {
    sonividens::audio::LiveAnalyzer analyzer(SR);
    for (float s : samples) analyzer.push_sample(s);
    return analyzer.latest();
}

#define CHECK(cond)                                                            \
    do {                                                                       \
        if (!(cond)) {                                                         \
            std::fprintf(stderr, "FAIL: %s (line %d)\n", #cond, __LINE__);     \
            return EXIT_FAILURE;                                               \
        }                                                                      \
    } while (0)

int test_silence() {
    auto f = run(silence(4096));
    CHECK(f.bands.bass     < 0.01f);
    CHECK(f.bands.high     < 0.01f);
    CHECK(f.rms            < 0.01f);
    return 0;
}

int test_bass_sine() {
    auto f = run(sine(80.0f, 4096));
    CHECK(f.bands.bass > f.bands.sub_bass);
    CHECK(f.bands.bass > f.bands.low_mid);
    CHECK(f.bands.bass > f.bands.mid);
    CHECK(f.bands.bass > f.bands.presence);
    CHECK(f.bands.bass > f.bands.high);
    return 0;
}

int test_high_sine() {
    auto f = run(sine(8000.0f, 4096));
    CHECK(f.bands.high > f.bands.bass);
    CHECK(f.bands.high > f.bands.mid);
    return 0;
}

int test_onset_transition() {
    sonividens::audio::LiveAnalyzer analyzer(SR);
    for (float s : silence(2048)) analyzer.push_sample(s);
    bool fired = false;
    int  hops  = 0;
    for (float s : sine(1000.0f, 2048)) {
        if (analyzer.push_sample(s)) {
            ++hops;
            if (analyzer.latest().onset_strength > 0.1f) { fired = true; break; }
            if (hops >= 2) break;
        }
    }
    CHECK(fired);
    return 0;
}

int test_pink_noise_spread() {
    auto f = run(pink_noise(8192, /*seed=*/42));
    const float bands[6] = {
        f.bands.sub_bass, f.bands.bass, f.bands.low_mid,
        f.bands.mid,      f.bands.presence, f.bands.high
    };
    for (float v : bands) CHECK(v > 0.005f);
    float sorted[6];
    std::copy(std::begin(bands), std::end(bands), std::begin(sorted));
    std::sort(std::begin(sorted), std::end(sorted));
    const float median = 0.5f * (sorted[2] + sorted[3]);
    for (float v : bands) CHECK(v <= 5.0f * median);
    return 0;
}

} // namespace

int main() {
    if (int rc = test_silence();            rc != 0) return rc;
    if (int rc = test_bass_sine();          rc != 0) return rc;
    if (int rc = test_high_sine();          rc != 0) return rc;
    if (int rc = test_onset_transition();   rc != 0) return rc;
    if (int rc = test_pink_noise_spread();  rc != 0) return rc;
    std::printf("analyzer tests: OK\n");
    return EXIT_SUCCESS;
}

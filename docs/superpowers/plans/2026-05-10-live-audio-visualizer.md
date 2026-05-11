# Live audio visualizer — implementation plan

> **For agentic workers:** REQUIRED: Use superpowers:subagent-driven-development (if subagents available) or superpowers:executing-plans to implement this plan. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make Sonividens's existing shader pipeline react to whatever Windows is currently playing (Spotify, Chrome, etc.) by replacing the baked-feature input with live WASAPI loopback capture and an in-process FFT analyzer. The user picks an output device at startup and can manually cycle shaders with the keyboard.

**Architecture:** Three threads. WASAPI capture thread pulls system-mixed audio, downmixes to mono, and runs windowed FFT to produce a `FeatureFrame` (six per-band magnitudes + RMS + flux/onset/beat). Main render thread reads the latest frame each vsync, feeds it to the existing `VisualizerDirector`, and lets keyboard input override the shader choice. The existing `FeatureBank`, `Conductor`, `ScoreProcessor`, `CommandMatcher`, and `EventScheduler` stay in the codebase but are not called from the live-mode loop.

**Tech Stack:** C++20, CMake 3.20+, Win32 / WASAPI / OpenGL, MSVC (Visual Studio 2022). Zero new third-party dependencies. New Windows libs linked: `ole32.lib`, `mmdevapi.lib`.

**Reference:** Full design at [docs/superpowers/specs/2026-05-10-live-audio-visualizer-design.md](../specs/2026-05-10-live-audio-visualizer-design.md). When this plan and the spec disagree, the spec wins — flag the contradiction.

**Build & test commands** (run from project root):

```bash
# Default build (no tests):
"C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe" -S . -B build
"C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe" --build build

# Tests opt-in:
"C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe" -S . -B build -Dsonividens_BUILD_TESTS=ON
"C:/Program Files/Microsoft Visual Studio/18/Community/Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe" --build build
./build/Debug/sonividens_tests.exe
```

The Developer Command Prompt for VS 2022 also works and shortens the cmake invocation to just `cmake`.

---

## File map

**New files:**

- `src/audio/fft.hpp` / `fft.cpp` — radix-2 Cooley-Tukey, real-input forward FFT with built-in self-test.
- `src/audio/live_analyzer.hpp` / `live_analyzer.cpp` — windowing, FFT magnitude → 6 bands, spectral flux, RMS, smoothing, owns the latest `FeatureFrame`.
- `src/audio/live_capture.hpp` / `live_capture.cpp` — WASAPI device enumeration + loopback capture thread + downmix.
- `src/tests/fft_test.cpp` — calls `FFT::self_test()` and verifies it returns true.
- `src/tests/analyzer_test.cpp` — feeds canned waveforms through `LiveAnalyzer` and asserts on the resulting `FeatureFrame`.

**Modified files:**

- `CMakeLists.txt` — add new sources, link `ole32.lib`/`mmdevapi.lib`, add opt-in `sonividens_BUILD_TESTS` option and `sonividens_tests` target.
- `src/render/window.hpp` / `window.cpp` — add a key-press queue populated from `WM_KEYDOWN`, expose `was_key_pressed(int vkey)`.
- `src/render/visualizer.hpp` / `visualizer.cpp` — add free function `next_shader(VisualShaderId)` that wraps Mosaic→Aurora→Bloom→CRT→Mosaic.
- `src/app.hpp` / `app.cpp` — replace baked-feature loop body with live-capture path, add console device picker, add shader-override key handling.
- `README.md`, `STATUS.md`, `CLAUDE.md` — document live-audio mode, key bindings, supported audio formats; tick the Phase 2 roadmap item.

**Untouched (kept for future reuse):** `audio/feature_bank.{hpp,cpp}`, `audio/features.{hpp,cpp}`, `core/conductor.{hpp,cpp}`, `core/scheduler.{hpp,cpp}`, `game/command.{hpp,cpp}`, `game/scoring.{hpp,cpp}`.

---

## Phase 0 — Test infrastructure

Set up the opt-in `sonividens_tests` target before any TDD so subsequent phases can run tests immediately.

### Task 0.1: Add CMake test option and stub target

**Files:**
- Modify: `CMakeLists.txt`
- Create: `src/tests/fft_test.cpp` (one-line stub for now)

- [ ] **Step 1: Create the stub test file** so CMake has something to point at.

```cpp
// src/tests/fft_test.cpp
#include <cstdlib>
int main() { return EXIT_SUCCESS; }
```

- [ ] **Step 2: Modify `CMakeLists.txt`** to add the option and the test target. Append after the existing `target_link_libraries` block:

```cmake
option(sonividens_BUILD_TESTS "Build optional offline test executables" OFF)

if (sonividens_BUILD_TESTS)
  add_executable(sonividens_tests
    src/tests/fft_test.cpp
    # additional test sources and the shared audio sources
    # are added in later phases of the plan
  )
  target_include_directories(sonividens_tests PRIVATE src)
  if (MSVC)
    target_compile_options(sonividens_tests PRIVATE /W4 /permissive-)
  else()
    target_compile_options(sonividens_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()
```

- [ ] **Step 3: Configure with tests enabled.**

Run: `cmake -S . -B build -Dsonividens_BUILD_TESTS=ON`
Expected: configure succeeds; `build/sonividens_tests.vcxproj` exists.

- [ ] **Step 4: Build and run the stub test.**

Run: `cmake --build build` then `./build/Debug/sonividens_tests.exe`
Expected: build succeeds; test exits with code 0.

- [ ] **Step 5: Commit.**

```bash
git add CMakeLists.txt src/tests/fft_test.cpp
git commit -m "test: add sonividens_BUILD_TESTS option and stub test target"
```

---

## Phase 1 — FFT (TDD)

Build the radix-2 Cooley-Tukey FFT bottom-up, with the spec's self-test as the failing test that drives the implementation.

### Task 1.1: Write the failing FFT self-test

**Files:**
- Modify: `src/tests/fft_test.cpp`

- [ ] **Step 1: Replace the stub** with a real test that calls `FFT::self_test()`.

```cpp
// src/tests/fft_test.cpp
#include "audio/fft.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

int main() {
    if (!sonividens::audio::FFT::self_test()) {
        std::fprintf(stderr, "FFT self-test failed\n");
        return EXIT_FAILURE;
    }
    std::printf("FFT self-test: OK\n");
    return EXIT_SUCCESS;
}
```

- [ ] **Step 2: Build to confirm it fails to compile.**

Run: `cmake --build build`
Expected: FAIL with "cannot open include file: 'audio/fft.hpp'" or equivalent.

### Task 1.2: Scaffold `audio::FFT`

**Files:**
- Create: `src/audio/fft.hpp`, `src/audio/fft.cpp`
- Modify: `CMakeLists.txt` — add `src/audio/fft.cpp` to both `sonividens` and `sonividens_tests` targets.

- [ ] **Step 1: Write the header** exactly as specified in the design doc.

```cpp
// src/audio/fft.hpp
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace sonividens::audio {

class FFT {
public:
    explicit FFT(std::size_t size);
    // Output length is size/2 + 1 (DC through Nyquist inclusive).
    void forward_real(std::span<const float> input,
                      std::span<float>        magnitudes);
    static bool self_test();
private:
    std::size_t           size_;
    std::vector<float>    twiddle_cos_, twiddle_sin_;
    std::vector<float>    real_, imag_;
    std::vector<unsigned> bit_reverse_;
};

} // namespace sonividens::audio
```

- [ ] **Step 2: Write a skeleton `.cpp`** that compiles but fails the self-test.

```cpp
// src/audio/fft.cpp
#include "audio/fft.hpp"

#include <cmath>
#include <numbers>

namespace sonividens::audio {

FFT::FFT(std::size_t size) : size_(size) {}

void FFT::forward_real(std::span<const float>, std::span<float> magnitudes) {
    for (auto& m : magnitudes) m = 0.0f;
}

bool FFT::self_test() {
    return false; // intentional: drives Phase 1 TDD
}

} // namespace sonividens::audio
```

- [ ] **Step 3: Add `src/audio/fft.cpp` to both targets** in `CMakeLists.txt`. The main-app target's `add_executable(sonividens ...)` list and the `sonividens_tests` list both need it.

- [ ] **Step 4: Build and confirm the test now compiles but fails at runtime.**

Run: `cmake --build build` then `./build/Debug/sonividens_tests.exe`
Expected: build OK; exit code != 0; stderr says "FFT self-test failed".

### Task 1.3: Implement bit-reversal table and twiddle factors

**Files:**
- Modify: `src/audio/fft.cpp`

- [ ] **Step 1: Replace the constructor body** with table pre-computation. `size_` must be a power of two; the constructor asserts this in debug.

```cpp
FFT::FFT(std::size_t size) : size_(size) {
    // Require power of two.
    assert(size > 0 && (size & (size - 1)) == 0);

    twiddle_cos_.resize(size_ / 2);
    twiddle_sin_.resize(size_ / 2);
    for (std::size_t k = 0; k < size_ / 2; ++k) {
        const double theta = -2.0 * std::numbers::pi * static_cast<double>(k)
                                  / static_cast<double>(size_);
        twiddle_cos_[k] = static_cast<float>(std::cos(theta));
        twiddle_sin_[k] = static_cast<float>(std::sin(theta));
    }

    bit_reverse_.resize(size_);
    const unsigned log2n = [&]{
        unsigned n = 0;
        while ((1u << n) < size_) ++n;
        return n;
    }();
    for (unsigned i = 0; i < size_; ++i) {
        unsigned r = 0;
        for (unsigned b = 0; b < log2n; ++b)
            if (i & (1u << b)) r |= 1u << (log2n - 1 - b);
        bit_reverse_[i] = r;
    }

    real_.resize(size_);
    imag_.resize(size_);
}
```

Add `#include <cassert>` at the top of the file.

- [ ] **Step 2: Build (test still fails because forward_real/self_test are unimplemented).**

Run: `cmake --build build`
Expected: build OK.

### Task 1.4: Implement `forward_real`

**Files:**
- Modify: `src/audio/fft.cpp`

- [ ] **Step 1: Replace the stub** with the iterative Cooley-Tukey body.

```cpp
void FFT::forward_real(std::span<const float> input,
                       std::span<float>        magnitudes) {
    assert(input.size() == size_);
    assert(magnitudes.size() == size_ / 2 + 1);

    // Bit-reversed copy of real input into real_; imag_ starts at zero.
    for (std::size_t i = 0; i < size_; ++i) {
        real_[bit_reverse_[i]] = input[i];
        imag_[i] = 0.0f;
    }

    // Iterative butterflies. m doubles each stage.
    for (std::size_t m = 2; m <= size_; m <<= 1) {
        const std::size_t half = m / 2;
        const std::size_t step = size_ / m;
        for (std::size_t k = 0; k < size_; k += m) {
            for (std::size_t j = 0; j < half; ++j) {
                const std::size_t tw = j * step;
                const float wr = twiddle_cos_[tw];
                const float wi = twiddle_sin_[tw];
                const float tr = wr * real_[k + j + half] - wi * imag_[k + j + half];
                const float ti = wr * imag_[k + j + half] + wi * real_[k + j + half];
                real_[k + j + half] = real_[k + j] - tr;
                imag_[k + j + half] = imag_[k + j] - ti;
                real_[k + j]        = real_[k + j] + tr;
                imag_[k + j]        = imag_[k + j] + ti;
            }
        }
    }

    // Magnitudes for bins 0..N/2 inclusive.
    for (std::size_t i = 0; i < size_ / 2 + 1; ++i) {
        magnitudes[i] = std::sqrt(real_[i] * real_[i] + imag_[i] * imag_[i]);
    }
}
```

- [ ] **Step 2: Build.**

Run: `cmake --build build`
Expected: build OK.

### Task 1.5: Implement `self_test`

**Files:**
- Modify: `src/audio/fft.cpp`

- [ ] **Step 1: Replace the stub** with the spec's 1 kHz sine test.

```cpp
bool FFT::self_test() {
    constexpr std::size_t   N           = 1024;
    constexpr std::uint32_t sample_rate = 48000;
    constexpr float         test_freq   = 1000.0f;
    const float bin_hz = static_cast<float>(sample_rate) / static_cast<float>(N);
    const std::size_t expected_bin =
        static_cast<std::size_t>(std::round(test_freq / bin_hz)); // 21

    std::vector<float> input(N);
    for (std::size_t i = 0; i < N; ++i) {
        input[i] = std::sin(2.0f * static_cast<float>(std::numbers::pi)
                                 * test_freq
                                 * static_cast<float>(i)
                                 / static_cast<float>(sample_rate));
    }

    FFT fft(N);
    std::vector<float> mag(N / 2 + 1);
    fft.forward_real(input, mag);

    std::size_t peak = 0;
    for (std::size_t i = 1; i < mag.size(); ++i) {
        if (mag[i] > mag[peak]) peak = i;
    }

    return peak >= expected_bin - 1 && peak <= expected_bin + 1;
}
```

Add `#include <cstdint>` at the top of the file.

- [ ] **Step 2: Build and run the test.**

Run: `cmake --build build` then `./build/Debug/sonividens_tests.exe`
Expected: stdout shows `FFT self-test: OK`; exit code 0.

- [ ] **Step 3: Commit.**

```bash
git add src/audio/fft.hpp src/audio/fft.cpp src/tests/fft_test.cpp CMakeLists.txt
git commit -m "feat(audio): add radix-2 real-input FFT with 1 kHz self-test"
```

---

## Phase 2 — `LiveAnalyzer` (TDD)

Five offline tests drive the analyzer. Each test goes red → green in its own commit.

### Task 2.1: Scaffold `LiveAnalyzer` and add the test executable

**Files:**
- Create: `src/audio/live_analyzer.hpp`, `src/audio/live_analyzer.cpp`
- Create: `src/tests/analyzer_test.cpp`
- Modify: `CMakeLists.txt` — add `live_analyzer.cpp` to both targets, add `analyzer_test.cpp` and `features.cpp` to `sonividens_tests`.

- [ ] **Step 1: Write the header** exactly as specified.

```cpp
// src/audio/live_analyzer.hpp
#pragma once

#include "audio/features.hpp"
#include "audio/fft.hpp"

#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace sonividens::audio {

class LiveAnalyzer {
public:
    LiveAnalyzer(std::uint32_t sample_rate,
                 std::size_t   window_size = 1024,
                 std::size_t   hop_size    = 256);
    bool push_sample(float mono_sample);
    [[nodiscard]] FeatureFrame latest() const;
private:
    void analyze_();
    std::uint32_t        sample_rate_;
    std::size_t          window_size_, hop_size_;
    std::vector<float>   buffer_;
    std::size_t          write_idx_ = 0;
    std::size_t          since_last_hop_ = 0;
    std::vector<float>   hann_window_;
    std::vector<float>   magnitudes_, prev_magnitudes_;
    FFT                  fft_;
    mutable std::mutex   frame_mutex_;
    FeatureFrame         latest_frame_ {};
    float sub_bass_smooth_ = 0, bass_smooth_ = 0, low_mid_smooth_ = 0;
    float mid_smooth_      = 0, presence_smooth_ = 0, high_smooth_ = 0;
    float onset_smooth_    = 0, beat_smooth_     = 0;
};

} // namespace sonividens::audio
```

- [ ] **Step 2: Write a skeleton `.cpp`** that compiles but does no analysis yet.

```cpp
// src/audio/live_analyzer.cpp
#include "audio/live_analyzer.hpp"

#include <cmath>
#include <numbers>

namespace sonividens::audio {

LiveAnalyzer::LiveAnalyzer(std::uint32_t sample_rate,
                           std::size_t   window_size,
                           std::size_t   hop_size)
    : sample_rate_(sample_rate),
      window_size_(window_size),
      hop_size_(hop_size),
      buffer_(window_size, 0.0f),
      hann_window_(window_size, 0.0f),
      magnitudes_(window_size / 2 + 1, 0.0f),
      prev_magnitudes_(window_size / 2 + 1, 0.0f),
      fft_(window_size) {
    for (std::size_t i = 0; i < window_size_; ++i) {
        hann_window_[i] = 0.5f
            - 0.5f * std::cos(2.0f * static_cast<float>(std::numbers::pi)
                                   * static_cast<float>(i)
                                   / static_cast<float>(window_size_ - 1));
    }
}

bool LiveAnalyzer::push_sample(float mono_sample) {
    buffer_[write_idx_] = mono_sample;
    write_idx_ = (write_idx_ + 1) % window_size_;
    if (++since_last_hop_ >= hop_size_) {
        since_last_hop_ = 0;
        analyze_();
        return true;
    }
    return false;
}

FeatureFrame LiveAnalyzer::latest() const {
    std::lock_guard<std::mutex> lock(frame_mutex_);
    return latest_frame_;
}

void LiveAnalyzer::analyze_() {
    // Implementation lands incrementally in tasks 2.2–2.5.
}

} // namespace sonividens::audio
```

- [ ] **Step 3: Write the test harness skeleton** — a single `main()` with a small framework of helper functions for synthesizing waveforms.

```cpp
// src/tests/analyzer_test.cpp
#include "audio/live_analyzer.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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

} // namespace

int main() {
    if (int rc = test_silence(); rc != 0) return rc;
    std::printf("analyzer tests: OK\n");
    return EXIT_SUCCESS;
}
```

- [ ] **Step 4: Update `CMakeLists.txt`** so `sonividens_tests` builds both test sources and the analyzer.

```cmake
if (sonividens_BUILD_TESTS)
  add_executable(sonividens_tests
    src/tests/fft_test.cpp
    src/tests/analyzer_test.cpp
    src/audio/fft.cpp
    src/audio/live_analyzer.cpp
    src/audio/features.cpp
  )
  # ...rest of the existing block stays the same
endif()
```

Note: the test target intentionally has *two* `main()` functions across `fft_test.cpp` and `analyzer_test.cpp`. Resolve this by keeping `fft_test.cpp` as a separate target. **Replace the block** with two test executables:

```cmake
if (sonividens_BUILD_TESTS)
  add_executable(sonividens_fft_test
    src/tests/fft_test.cpp
    src/audio/fft.cpp
  )
  target_include_directories(sonividens_fft_test PRIVATE src)

  add_executable(sonividens_analyzer_test
    src/tests/analyzer_test.cpp
    src/audio/fft.cpp
    src/audio/live_analyzer.cpp
    src/audio/features.cpp
  )
  target_include_directories(sonividens_analyzer_test PRIVATE src)

  if (MSVC)
    target_compile_options(sonividens_fft_test      PRIVATE /W4 /permissive-)
    target_compile_options(sonividens_analyzer_test PRIVATE /W4 /permissive-)
  else()
    target_compile_options(sonividens_fft_test      PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(sonividens_analyzer_test PRIVATE -Wall -Wextra -Wpedantic)
  endif()
endif()
```

Update Phase 0 commit-message reference if needed; the option name `sonividens_BUILD_TESTS` is unchanged.

- [ ] **Step 5: Re-configure with the new structure.**

Run: `cmake -S . -B build -Dsonividens_BUILD_TESTS=ON`
Expected: configure OK; both test targets exist.

- [ ] **Step 6: Build and run both tests.**

Run: `cmake --build build` then `./build/Debug/sonividens_fft_test.exe` and `./build/Debug/sonividens_analyzer_test.exe`
Expected: FFT test passes (`FFT self-test: OK`); analyzer test passes (`analyzer tests: OK`) — but only because `analyze_()` doesn't run any assertions yet.

### Task 2.2: Implement bands + RMS to satisfy the silence test (and prepare for sine tests)

**Files:**
- Modify: `src/audio/live_analyzer.cpp`

- [ ] **Step 1: Implement `analyze_()`** with windowing, FFT, bands, and RMS, using the spec's smoothing rules. Skip flux/onset/beat for now (they default to 0).

```cpp
void LiveAnalyzer::analyze_() {
    // 1. Windowed copy: oldest sample first.
    std::vector<float> windowed(window_size_, 0.0f);
    for (std::size_t i = 0; i < window_size_; ++i) {
        const std::size_t idx = (write_idx_ + i) % window_size_;
        windowed[i] = buffer_[idx] * hann_window_[i];
    }

    // 2. FFT magnitudes.
    std::swap(prev_magnitudes_, magnitudes_);
    fft_.forward_real(windowed, magnitudes_);

    // 3. RMS from raw (unwindowed) buffer.
    float sum_sq = 0.0f;
    for (float v : buffer_) sum_sq += v * v;
    const float rms = std::sqrt(sum_sq / static_cast<float>(window_size_));

    // 4. Bands. Map FFT bin index -> Hz; sum |X|^2 in range, then sqrt and normalize by bin count.
    auto band = [&](float lo_hz, float hi_hz) {
        const float bin_hz = static_cast<float>(sample_rate_)
                           / static_cast<float>(window_size_);
        const std::size_t lo = static_cast<std::size_t>(std::ceil (lo_hz / bin_hz));
        const std::size_t hi = static_cast<std::size_t>(std::floor(hi_hz / bin_hz));
        if (hi < lo || hi >= magnitudes_.size()) return 0.0f;
        float energy = 0.0f;
        for (std::size_t i = lo; i <= hi; ++i) energy += magnitudes_[i] * magnitudes_[i];
        const float n = static_cast<float>(hi - lo + 1);
        const float normalized = std::sqrt(energy) / n;
        return std::clamp(normalized, 0.0f, 1.0f);
    };

    const float sb_raw = band(   20.0f,    60.0f);
    const float b_raw  = band(   60.0f,   250.0f);
    const float lm_raw = band(  250.0f,   500.0f);
    const float m_raw  = band(  500.0f,  2000.0f);
    const float pr_raw = band( 2000.0f,  4000.0f);
    const float h_raw  = band( 4000.0f, 20000.0f);

    auto smooth = [](float& state, float new_val, float a_rise, float a_fall) {
        const float a = (new_val > state) ? a_rise : a_fall;
        state = a * new_val + (1.0f - a) * state;
        return state;
    };

    const float sb = smooth(sub_bass_smooth_, sb_raw, 0.30f, 0.15f);
    const float b  = smooth(bass_smooth_,     b_raw,  0.30f, 0.15f);
    const float lm = smooth(low_mid_smooth_,  lm_raw, 0.40f, 0.25f);
    const float m  = smooth(mid_smooth_,      m_raw,  0.40f, 0.25f);
    const float pr = smooth(presence_smooth_, pr_raw, 0.55f, 0.35f);
    const float h  = smooth(high_smooth_,     h_raw,  0.55f, 0.35f);

    {
        std::lock_guard<std::mutex> lock(frame_mutex_);
        latest_frame_.bands.sub_bass = sb;
        latest_frame_.bands.bass     = b;
        latest_frame_.bands.low_mid  = lm;
        latest_frame_.bands.mid      = m;
        latest_frame_.bands.presence = pr;
        latest_frame_.bands.high     = h;
        latest_frame_.rms            = rms;
    }
}
```

Add `#include <algorithm>` for `std::clamp`.

- [ ] **Step 2: Build and run the analyzer test.**

Run: `cmake --build build` then `./build/Debug/sonividens_analyzer_test.exe`
Expected: PASS (`analyzer tests: OK`).

### Task 2.3: Add the 80 Hz and 8 kHz sine tests

**Files:**
- Modify: `src/tests/analyzer_test.cpp`

- [ ] **Step 1: Add two test functions** that assert which band dominates.

```cpp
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
```

Wire them into `main()`:

```cpp
int main() {
    if (int rc = test_silence();    rc != 0) return rc;
    if (int rc = test_bass_sine();  rc != 0) return rc;
    if (int rc = test_high_sine();  rc != 0) return rc;
    std::printf("analyzer tests: OK\n");
    return EXIT_SUCCESS;
}
```

- [ ] **Step 2: Build and run.**

Run: `cmake --build build` then `./build/Debug/sonividens_analyzer_test.exe`
Expected: PASS. If a test fails, the most likely cause is the band Hz→bin mapping in `analyze_()`. Tune ranges to spec; do not weaken the test.

### Task 2.4: Implement spectral flux + onset + beat, add transition test

**Files:**
- Modify: `src/audio/live_analyzer.cpp`
- Modify: `src/tests/analyzer_test.cpp`

- [ ] **Step 1: Add flux/onset/beat to `analyze_()`** before the mutex block.

```cpp
// After computing magnitudes_, before the band block:
float flux = 0.0f;
for (std::size_t i = 0; i < magnitudes_.size(); ++i) {
    const float diff = magnitudes_[i] - prev_magnitudes_[i];
    if (diff > 0.0f) flux += diff;
}
flux /= static_cast<float>(magnitudes_.size());
flux = std::clamp(flux, 0.0f, 1.0f);

const float onset = smooth(onset_smooth_, flux, 0.70f, 0.15f);
const float beat  = smooth(beat_smooth_,  onset, 0.20f, 0.10f);
```

Inside the mutex block, add:

```cpp
latest_frame_.spectral_flux  = flux;
latest_frame_.onset_strength = onset;
latest_frame_.beat_strength  = beat;
```

- [ ] **Step 2: Add the transition test.**

```cpp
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
```

Wire it into `main()`.

- [ ] **Step 3: Build and run.**

Run: `cmake --build build` then `./build/Debug/sonividens_analyzer_test.exe`
Expected: PASS.

### Task 2.5: Add the pink-noise spread test

**Files:**
- Modify: `src/tests/analyzer_test.cpp`

- [ ] **Step 1: Add the test.**

```cpp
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
```

Add `#include <algorithm>` and `#include <iterator>` if not already present, then wire the test into `main()`.

- [ ] **Step 2: Build and run.**

Run: `cmake --build build` then `./build/Debug/sonividens_analyzer_test.exe`
Expected: PASS. If pink-noise spread fails, the band normalization may be over-correcting or under-correcting; revisit the bin-count divisor before relaxing the 5× median bound.

- [ ] **Step 3: Commit Phase 2.**

```bash
git add src/audio/live_analyzer.hpp src/audio/live_analyzer.cpp \
        src/tests/analyzer_test.cpp CMakeLists.txt
git commit -m "feat(audio): add LiveAnalyzer with windowed FFT, bands, flux, RMS"
```

---

## Phase 3 — `LiveCapture` (WASAPI loopback)

WASAPI capture is not unit-tested — verification is the smoke test in Phase 6. Implementation is one big task split into substeps; commit at the end of the phase.

### Task 3.1: Implement `LiveCapture`

**Files:**
- Create: `src/audio/live_capture.hpp`, `src/audio/live_capture.cpp`
- Modify: `CMakeLists.txt` — add `live_capture.cpp` to the `sonividens` target only (not the test targets), and link `ole32.lib`/`mmdevapi.lib`.

- [ ] **Step 1: Write the header.**

```cpp
// src/audio/live_capture.hpp
#pragma once

#include "audio/features.hpp"
#include "audio/live_analyzer.hpp"

#include <atomic>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace sonividens::audio {

struct AudioDeviceInfo {
    std::wstring id;
    std::string  friendly_name;
    bool         is_default = false;
};

class LiveCapture {
public:
    LiveCapture();
    ~LiveCapture();
    LiveCapture(const LiveCapture&) = delete;
    LiveCapture& operator=(const LiveCapture&) = delete;

    static std::vector<AudioDeviceInfo> enumerate_render_devices();

    // device_id == L"" -> use default eConsole render endpoint.
    bool start(const std::wstring& device_id = L"");
    void stop();
    [[nodiscard]] FeatureFrame latest() const;
    [[nodiscard]] bool         is_active() const { return active_.load(); }

private:
    void capture_loop_(std::wstring device_id);

    std::unique_ptr<LiveAnalyzer> analyzer_;
    std::thread       thread_;
    std::atomic<bool> running_ {false};
    std::atomic<bool> active_  {false};
};

} // namespace sonividens::audio
```

- [ ] **Step 2: Write the implementation.** All COM/WASAPI handles stay local to `capture_loop_` — no `void*` members needed because the lifetime is bounded by the thread.

```cpp
// src/audio/live_capture.cpp
#include "audio/live_capture.hpp"

#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>

#include <atlbase.h>  // CComPtr if available; otherwise raw IUnknown*.
#include <chrono>
#include <iostream>
#include <thread>

namespace sonividens::audio {

namespace {

std::string narrow(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0,
                                      w.data(), static_cast<int>(w.size()),
                                      nullptr, 0, nullptr, nullptr);
    std::string out(static_cast<std::size_t>(n), '\0');
    WideCharToMultiByte(CP_UTF8, 0,
                        w.data(), static_cast<int>(w.size()),
                        out.data(), n, nullptr, nullptr);
    return out;
}

bool is_float_format(const WAVEFORMATEX* wf) {
    if (!wf) return false;
    if (wf->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) return true;
    if (wf->wFormatTag == WAVE_FORMAT_EXTENSIBLE) {
        const auto* ext = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(wf);
        return IsEqualGUID(ext->SubFormat, KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
    }
    return false;
}

} // namespace

LiveCapture::LiveCapture()  = default;
LiveCapture::~LiveCapture() { stop(); }

std::vector<AudioDeviceInfo> LiveCapture::enumerate_render_devices() {
    std::vector<AudioDeviceInfo> out;
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool initialized_com = (hr == S_OK || hr == S_FALSE);

    IMMDeviceEnumerator* enumerator = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&enumerator)))) {
        if (initialized_com) CoUninitialize();
        return out;
    }

    IMMDevice* default_device = nullptr;
    enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &default_device);
    LPWSTR default_id = nullptr;
    if (default_device) default_device->GetId(&default_id);

    IMMDeviceCollection* coll = nullptr;
    enumerator->EnumAudioEndpoints(eRender, DEVICE_STATE_ACTIVE, &coll);
    UINT count = 0;
    if (coll) coll->GetCount(&count);

    for (UINT i = 0; i < count; ++i) {
        IMMDevice* dev = nullptr;
        if (FAILED(coll->Item(i, &dev))) continue;
        LPWSTR id = nullptr;
        dev->GetId(&id);

        IPropertyStore* props = nullptr;
        dev->OpenPropertyStore(STGM_READ, &props);
        PROPVARIANT name; PropVariantInit(&name);
        std::wstring friendly;
        if (props && SUCCEEDED(props->GetValue(PKEY_Device_FriendlyName, &name))
            && name.vt == VT_LPWSTR && name.pwszVal) {
            friendly = name.pwszVal;
        }
        PropVariantClear(&name);
        if (props) props->Release();

        AudioDeviceInfo info;
        info.id            = id ? id : L"";
        info.friendly_name = narrow(friendly);
        info.is_default    = (default_id && id && std::wstring(default_id) == id);
        out.push_back(std::move(info));

        if (id) CoTaskMemFree(id);
        dev->Release();
    }

    if (default_id) CoTaskMemFree(default_id);
    if (default_device) default_device->Release();
    if (coll) coll->Release();
    enumerator->Release();
    if (initialized_com) CoUninitialize();
    return out;
}

bool LiveCapture::start(const std::wstring& device_id) {
    if (running_.load()) return true;
    running_.store(true);
    thread_ = std::thread(&LiveCapture::capture_loop_, this, device_id);
    return true; // active_ flips true once the thread successfully opens the device
}

void LiveCapture::stop() {
    running_.store(false);
    if (thread_.joinable()) thread_.join();
    active_.store(false);
}

FeatureFrame LiveCapture::latest() const {
    if (!analyzer_) return {};
    return analyzer_->latest();
}

void LiveCapture::capture_loop_(std::wstring device_id) {
    HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool initialized_com = (hr == S_OK || hr == S_FALSE);

    IMMDeviceEnumerator* enumerator = nullptr;
    if (FAILED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr,
                                CLSCTX_ALL, __uuidof(IMMDeviceEnumerator),
                                reinterpret_cast<void**>(&enumerator)))) {
        if (initialized_com) CoUninitialize();
        return;
    }

    IMMDevice* device = nullptr;
    if (device_id.empty()) {
        enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    } else {
        enumerator->GetDevice(device_id.c_str(), &device);
    }
    if (!device) {
        enumerator->Release();
        if (initialized_com) CoUninitialize();
        return;
    }

    IAudioClient* audio_client = nullptr;
    if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
                                reinterpret_cast<void**>(&audio_client)))) {
        device->Release(); enumerator->Release();
        if (initialized_com) CoUninitialize();
        return;
    }

    WAVEFORMATEX* mix = nullptr;
    audio_client->GetMixFormat(&mix);
    const std::uint32_t sr = mix ? mix->nSamplesPerSec : 48000;
    const std::uint16_t ch = mix ? mix->nChannels       : 2;
    const bool is_float    = is_float_format(mix);
    const std::uint16_t bytes_per_sample =
        mix ? static_cast<std::uint16_t>(mix->wBitsPerSample / 8) : 4;

    constexpr REFERENCE_TIME hns_buffer = 200 * 10000; // 200 ms
    if (FAILED(audio_client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                        AUDCLNT_STREAMFLAGS_LOOPBACK,
                                        hns_buffer, 0, mix, nullptr))) {
        if (mix) CoTaskMemFree(mix);
        audio_client->Release(); device->Release(); enumerator->Release();
        if (initialized_com) CoUninitialize();
        return;
    }

    IAudioCaptureClient* capture_client = nullptr;
    audio_client->GetService(__uuidof(IAudioCaptureClient),
                             reinterpret_cast<void**>(&capture_client));

    analyzer_ = std::make_unique<LiveAnalyzer>(sr);

    if (FAILED(audio_client->Start())) {
        capture_client->Release(); audio_client->Release();
        device->Release(); enumerator->Release();
        if (mix) CoTaskMemFree(mix);
        if (initialized_com) CoUninitialize();
        return;
    }

    active_.store(true);

    while (running_.load()) {
        UINT32 packet_size = 0;
        if (FAILED(capture_client->GetNextPacketSize(&packet_size))) break;

        while (packet_size != 0 && running_.load()) {
            BYTE*  data         = nullptr;
            UINT32 frames_avail = 0;
            DWORD  flags        = 0;
            HRESULT ghr = capture_client->GetBuffer(&data, &frames_avail,
                                                    &flags, nullptr, nullptr);
            if (ghr == AUDCLNT_E_DEVICE_INVALIDATED) { running_.store(false); break; }
            if (FAILED(ghr)) break;

            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;

            for (UINT32 f = 0; f < frames_avail; ++f) {
                float mono = 0.0f;
                if (!silent) {
                    if (is_float) {
                        const float* p =
                            reinterpret_cast<const float*>(data + f * bytes_per_sample * ch);
                        for (std::uint16_t c = 0; c < ch; ++c) mono += p[c];
                    } else if (bytes_per_sample == 2) {
                        const std::int16_t* p =
                            reinterpret_cast<const std::int16_t*>(data + f * 2 * ch);
                        for (std::uint16_t c = 0; c < ch; ++c)
                            mono += static_cast<float>(p[c]) / 32768.0f;
                    }
                    if (ch > 0) mono /= static_cast<float>(ch);
                }
                analyzer_->push_sample(mono);
            }

            capture_client->ReleaseBuffer(frames_avail);
            if (FAILED(capture_client->GetNextPacketSize(&packet_size))) {
                running_.store(false);
                break;
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    audio_client->Stop();
    capture_client->Release();
    audio_client->Release();
    device->Release();
    enumerator->Release();
    if (mix) CoTaskMemFree(mix);
    if (initialized_com) CoUninitialize();

    active_.store(false);
}

} // namespace sonividens::audio
```

- [ ] **Step 3: Update `CMakeLists.txt`.** Add `src/audio/live_capture.cpp` to the `sonividens` target's source list, and append the WASAPI libs to the Windows link line:

```cmake
if (MSVC)
  target_compile_options(sonividens PRIVATE /W4 /permissive-)
  target_link_libraries(sonividens PRIVATE
    opengl32.lib user32.lib gdi32.lib
    ole32.lib mmdevapi.lib)
else()
  target_compile_options(sonividens PRIVATE -Wall -Wextra -Wpedantic)
  target_link_libraries(sonividens PRIVATE GL X11)
endif()
```

- [ ] **Step 4: Build (no run yet — App doesn't call it).**

Run: `cmake --build build`
Expected: build succeeds. If `<atlbase.h>` is unavailable, remove the `#include <atlbase.h>` line — the implementation above doesn't use `CComPtr`.

- [ ] **Step 5: Commit Phase 3.**

```bash
git add src/audio/live_capture.hpp src/audio/live_capture.cpp CMakeLists.txt
git commit -m "feat(audio): add WASAPI loopback capture with device enumeration"
```

---

## Phase 4 — `Window` key queue + `next_shader` helper

Two small, independent additions that App will rely on.

### Task 4.1: Add the key queue to `Window`

**Files:**
- Modify: `src/render/window.hpp`, `src/render/window.cpp`

- [ ] **Step 1: Update `window.hpp`.** Replace the `should_close_` member with a `WindowState` struct, and add the new public method.

```cpp
// in class Window:
public:
    bool was_key_pressed(int vkey);
private:
    struct WindowState {
        bool should_close = false;
        std::deque<int> key_queue;
    };
    WindowState state_;
    // (drop the old `bool should_close_` member)
```

Add `#include <deque>` to the header.

Update `should_close()` to return `state_.should_close;`.

- [ ] **Step 2: Update `window.cpp`.** The `window_proc` user-data pointer now points at `state_` instead of `should_close_`:

```cpp
// In window_proc, replace `bool* should_close = ...` with:
WindowState* state = reinterpret_cast<WindowState*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));

switch (msg) {
    case WM_CLOSE:
    case WM_DESTROY:
        if (state) state->should_close = true;
        PostQuitMessage(0);
        return 0;
    case WM_KEYDOWN:
        if (state) state->key_queue.push_back(static_cast<int>(wparam));
        return 0;
    case WM_SIZE:
        return 0;
}
```

`Window::WindowState` needs to be visible to `window_proc`; declare it as a public nested type or move it into the unnamed namespace inside `window.cpp`. Simplest: keep the nested type and use the qualified name inside `window.cpp`.

In `Window::init()`, change `&should_close_` to `&state_` in the `CreateWindowExA` call.

Add the new method:

```cpp
bool Window::was_key_pressed(int vkey) {
    for (auto it = state_.key_queue.begin(); it != state_.key_queue.end(); ++it) {
        if (*it == vkey) {
            state_.key_queue.erase(it);
            return true;
        }
    }
    return false;
}
```

- [ ] **Step 3: Build.**

Run: `cmake --build build`
Expected: build OK.

- [ ] **Step 4: Commit.**

```bash
git add src/render/window.hpp src/render/window.cpp
git commit -m "feat(render): add key-press queue and was_key_pressed to Window"
```

### Task 4.2: Add `next_shader` helper

**Files:**
- Modify: `src/render/visualizer.hpp`, `src/render/visualizer.cpp`

- [ ] **Step 1: Declare in the header.**

```cpp
// At namespace scope, after the VisualizerDirector class:
[[nodiscard]] VisualShaderId next_shader(VisualShaderId current);
// Order: PixelMosaic → AuroraRibbon → BloomTunnel → CRTScope → PixelMosaic
```

- [ ] **Step 2: Define in the .cpp.**

```cpp
VisualShaderId next_shader(VisualShaderId current) {
    switch (current) {
        case VisualShaderId::PixelMosaic:  return VisualShaderId::AuroraRibbon;
        case VisualShaderId::AuroraRibbon: return VisualShaderId::BloomTunnel;
        case VisualShaderId::BloomTunnel:  return VisualShaderId::CRTScope;
        case VisualShaderId::CRTScope:     return VisualShaderId::PixelMosaic;
    }
    return VisualShaderId::PixelMosaic;
}
```

- [ ] **Step 3: Build and commit.**

```bash
cmake --build build
git add src/render/visualizer.hpp src/render/visualizer.cpp
git commit -m "feat(render): add next_shader cycling helper"
```

---

## Phase 5 — `App` integration

Replace the baked-feature loop body with the live path. The conductor / scheduler / scoring / matcher members stay declared but are no longer called.

### Task 5.1: Wire `LiveCapture`, device picker, key handling into `App`

**Files:**
- Modify: `src/app.hpp`, `src/app.cpp`

- [ ] **Step 1: Update `app.hpp`.** Add the new members; do not remove the old ones.

```cpp
#pragma once

#include "audio/feature_bank.hpp"
#include "audio/live_capture.hpp"
#include "core/conductor.hpp"
#include "core/scheduler.hpp"
#include "game/command.hpp"
#include "game/scoring.hpp"
#include "render/window.hpp"
#include "render/renderer.hpp"
#include "render/visualizer.hpp"

#include <optional>

namespace sonividens {

class App {
public:
    App();
    int run();

private:
    audio::FeatureBank                       feature_bank_;
    audio::LiveCapture                       live_capture_;
    core::Conductor                          conductor_;
    core::EventScheduler                     scheduler_;
    game::CommandBuffer                      command_buffer_;
    game::CommandMatcher                     matcher_;
    game::ScoreProcessor                     scoring_;
    render::Window                           window_;
    render::VisualRenderer                   renderer_;
    std::optional<render::VisualShaderId>    shader_override_;
};

} // namespace sonividens
```

- [ ] **Step 2: Rewrite `App::run()`** to drive the loop from live capture instead of `feature_bank_.sample()`. Replace the entire `run()` body. Keep the `App()` constructor unchanged.

```cpp
#include "app.hpp"

#include <chrono>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <windows.h>

#include "audio/fft.hpp"
#include "render/visualizer.hpp"

namespace sonividens {

int App::run() {
    if (!audio::FFT::self_test()) {
        std::cerr << "FFT self-test failed; aborting.\n";
        return 2;
    }
    std::cout << "FFT self-test: OK\n";

    if (!window_.init()) {
        std::cerr << "failed to initialize window\n";
        return 1;
    }
    if (!renderer_.init()) {
        std::cerr << "failed to initialize renderer\n";
        return 1;
    }

    const auto devices = audio::LiveCapture::enumerate_render_devices();
    if (devices.empty()) {
        std::cerr << "no audio output devices found; visuals will run idle.\n";
    } else {
        std::cout << "Available output devices:\n";
        for (std::size_t i = 0; i < devices.size(); ++i) {
            std::cout << "  [" << i << "] " << devices[i].friendly_name
                      << (devices[i].is_default ? " *" : "") << '\n';
        }
        std::cout << "select device [enter for default]: ";
        std::cout.flush();
        std::string line;
        std::getline(std::cin, line);

        std::wstring chosen_id;
        if (!line.empty()) {
            try {
                const std::size_t idx = std::stoul(line);
                if (idx < devices.size()) chosen_id = devices[idx].id;
            } catch (...) {
                // fall through with empty chosen_id (= default endpoint)
            }
        }
        if (!live_capture_.start(chosen_id)) {
            std::cerr << "live capture failed to start; visuals will run idle.\n";
        }
    }

    using clock = std::chrono::steady_clock;
    const auto                    t0 = clock::now();
    render::VisualizerDirector    visualizer;

    while (!window_.should_close()) {
        window_.poll_events();

        const double elapsed = std::chrono::duration<double>(clock::now() - t0).count();

        const auto frame = live_capture_.latest();
        auto       visual = visualizer.evaluate(frame, /*section=*/nullptr, elapsed);

        if (window_.was_key_pressed(VK_SPACE)) {
            const auto base = shader_override_.value_or(visual.shader);
            shader_override_ = render::next_shader(base);
        }
        if (window_.was_key_pressed('1')) shader_override_ = render::VisualShaderId::PixelMosaic;
        if (window_.was_key_pressed('2')) shader_override_ = render::VisualShaderId::AuroraRibbon;
        if (window_.was_key_pressed('3')) shader_override_ = render::VisualShaderId::BloomTunnel;
        if (window_.was_key_pressed('4')) shader_override_ = render::VisualShaderId::CRTScope;
        if (window_.was_key_pressed('0')) shader_override_.reset();

        if (shader_override_) visual.shader = *shader_override_;

        renderer_.render(visual, window_.width(), window_.height());
        window_.swap_buffers();

        Sleep(16);
    }

    live_capture_.stop();
    return 0;
}

} // namespace sonividens
```

- [ ] **Step 3: Build.**

Run: `cmake --build build`
Expected: build succeeds. Warnings about unused private members (`feature_bank_`, `conductor_`, `scheduler_`, `command_buffer_`, `matcher_`, `scoring_`) are expected and acceptable under `/W4`. If the build fails on those, suppress with `[[maybe_unused]]` on the declarations rather than removing them.

- [ ] **Step 4: Smoke test.**

Run: `./build/Debug/sonividens.exe` from the project root (so `assets/shaders/*.frag` resolve).
Expected:
- Console prints `FFT self-test: OK` and the device list.
- Pressing Enter (no number) selects default; pressing a valid index selects that device.
- Window opens at 1280×720.
- Play music in Spotify (or any other Windows app). The shader should react to the audio — bass-heavy passages push toward `BloomTunnel`, quiet passages stay on `PixelMosaic`.
- Press `1`/`2`/`3`/`4` to lock a specific shader; `Space` cycles; `0` returns to auto.
- Close the window — process exits within ~200 ms.

- [ ] **Step 5: Commit.**

```bash
git add src/app.hpp src/app.cpp
git commit -m "feat(app): drive visualizer from live WASAPI capture; add shader override keys"
```

---

## Phase 6 — Documentation

Final pass: update the three top-level docs so they describe what now exists.

### Task 6.1: Update README, STATUS, CLAUDE

**Files:**
- Modify: `README.md`, `STATUS.md`, `CLAUDE.md`

- [ ] **Step 1: README.md** — tick the Phase 2 roadmap item and add a "Live audio mode" section.

In the roadmap, change:
```
- [ ] Add live input mode with fallback visualization-only behavior.
```
to:
```
- [x] Add live input mode with fallback visualization-only behavior.
```

After the "Visualizer layer" section, add:

```markdown
## Live audio mode

The runtime now ships with a WASAPI loopback path. At startup, sonividens prints
the list of active render endpoints (Speakers, Headphones, HDMI, …); pick one
or press Enter to use the default. Whatever Windows is mixing through that
device — Spotify, Chrome, Discord, anything — drives the shader uniforms in
real time.

Key bindings while the window is focused:

| Key   | Action |
|-------|--------|
| `1`   | Force PixelMosaic shader |
| `2`   | Force AuroraRibbon shader |
| `3`   | Force BloomTunnel shader |
| `4`   | Force CRTScope shader |
| `Space` | Cycle to next shader |
| `0`   | Clear override; resume automatic selection |

Supported audio formats: 32-bit float (typical Windows mix format) and 16-bit
PCM. Other formats (24-bit packed, etc.) currently produce silence; extend
`LiveCapture::capture_loop_` if you need them.
```

- [ ] **Step 2: STATUS.md** — add a section describing the live audio work and the manual smoke checklist.

After the existing "Files added" section, add:

```markdown
## Live audio mode (added 2026-05-10)

### Files added
- `src/audio/fft.{hpp,cpp}` — radix-2 Cooley-Tukey FFT with built-in self-test
- `src/audio/live_analyzer.{hpp,cpp}` — windowed FFT → 6 spectrum bands + RMS + flux/onset/beat
- `src/audio/live_capture.{hpp,cpp}` — WASAPI loopback capture thread with device enumeration
- `src/tests/fft_test.cpp`, `src/tests/analyzer_test.cpp` — opt-in offline tests
- `docs/superpowers/specs/2026-05-10-live-audio-visualizer-design.md`
- `docs/superpowers/plans/2026-05-10-live-audio-visualizer.md`

### Files updated
- `CMakeLists.txt` — new sources, `ole32.lib`/`mmdevapi.lib`, `sonividens_BUILD_TESTS` option
- `src/render/window.{hpp,cpp}` — key-press queue, `was_key_pressed`
- `src/render/visualizer.{hpp,cpp}` — `next_shader` helper
- `src/app.{hpp,cpp}` — device picker, live-feature loop, shader-override key handling
- `README.md`, `CLAUDE.md`

### Manual smoke checklist
- [ ] Launch app; pick default device.
- [ ] Play a song in Spotify (or Chrome / YouTube).
- [ ] Bass-heavy passages → `BloomTunnel` engages automatically.
- [ ] Quiet passages → `PixelMosaic`.
- [ ] `1`/`2`/`3`/`4` switches shader; `Space` cycles; `0` returns to auto.
- [ ] Unplug headphones during playback → no crash.
- [ ] Close window → process exits cleanly within ~200 ms.
```

- [ ] **Step 3: CLAUDE.md** — add a paragraph under the architecture section.

After the `### render/` section, add:

```markdown
### audio/ (live path)

`audio::FFT` implements a real-input radix-2 Cooley-Tukey FFT with a built-in
self-test that runs at every `App::run()` startup. `audio::LiveAnalyzer` owns
a 1024-sample ring buffer, applies a Hann window every 256 samples, runs the
FFT, sums magnitudes into the six per-band fields of `FeatureFrame`, computes
spectral flux for `onset_strength`/`beat_strength`, and applies asymmetric
smoothing per field. `audio::LiveCapture` enumerates render endpoints,
initializes `IAudioClient` with `AUDCLNT_STREAMFLAGS_LOOPBACK`, and runs the
analysis on its own capture thread. The main loop reads `latest()` once per
vsync — the only synchronization is a small mutex inside `LiveAnalyzer` that
guards a single `FeatureFrame` struct copy.

The pre-baked `FeatureBank`, the `Conductor`, and the rhythm gameplay code
(`ScoreProcessor`, `CommandMatcher`, `EventScheduler`) remain in the codebase
but are not driven from `App::run()` in live mode. They are intact and ready
to be plumbed into a separate "rhythm" mode later.
```

- [ ] **Step 4: Commit.**

```bash
git add README.md STATUS.md CLAUDE.md
git commit -m "docs: document live audio mode, key bindings, smoke checklist"
```

---

## Acceptance criteria

The plan is complete when **all** of the following hold:

1. `cmake --build build` produces `sonividens.exe` with no errors.
2. `./build/Debug/sonividens_fft_test.exe` prints `FFT self-test: OK` and exits 0.
3. `./build/Debug/sonividens_analyzer_test.exe` prints `analyzer tests: OK` and exits 0.
4. Running `./build/Debug/sonividens.exe` from the project root:
   - Prints `FFT self-test: OK` and a device list with the default marked `*`.
   - Accepts Enter or a valid index at the prompt.
   - Opens the visualizer window.
   - The shaders react audibly when Spotify (or any other app) plays.
   - `1`/`2`/`3`/`4`/`Space`/`0` behave per the README table.
   - Closing the window terminates the process within ~200 ms.
5. README, STATUS, CLAUDE reflect the new mode.
6. The roadmap checkbox `Add live input mode with fallback visualization-only behavior` is ticked in README.

## Out of scope (do NOT do)

- Per-process / per-app capture (`ActivateAudioInterfaceAsync` + `VIRTUAL_AUDIO_DEVICE_PROCESS_LOOPBACK`).
- Real-time tempo / beat tracking.
- Linux WASAPI equivalent (PulseAudio / PipeWire monitor sources).
- Compact binary baking format for the offline path.
- MMCSS thread-priority boost for the capture thread.
- Removing or "tidying up" the conductor / scoring / matcher code paths. They stay in the tree.
- Reformatting unrelated files.

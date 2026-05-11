# Live audio visualizer — design spec

**Date:** 2026-05-10
**Status:** Approved (passed reviewer pass 2 on 2026-05-10)
**Owner:** TBD

## Goal

Make sonividens's existing shader pipeline react to whatever audio is playing on the user's Windows machine in real time, replacing the pre-baked feature file as the input source. The user picks an output device at startup and selects shaders manually with the keyboard.

## Non-goals

- Real-time beat / tempo tracking. The conductor and rhythm-gameplay code (`Conductor`, `ScoreProcessor`, `CommandMatcher`, `EventScheduler`) sit idle in this mode. They remain in the codebase, just unused by the main loop.
- Per-app capture (e.g., "only Spotify"). System-mixed output is the input; the user picks which output endpoint to capture.
- Heuristic section detection. Without baked sections, `VisualizerDirector` falls into its existing `default` branch (bass-driven choice between `PixelMosaic` and `BloomTunnel`), and the user can override the choice with keys.
- Any external dependency. The project's existing modules hand-roll their analogues (manual GL function loading, hand-written feature parser); the live audio path matches that ethos.
- Linux support. The render layer is already Windows-only; live capture follows the same constraint.

## Scope decisions

The design was settled by four sequential brainstorming choices:

1. **Mode = visuals only.** Rhythm gameplay is dropped from the run loop in this mode.
2. **Shader selection = manual cycle.** Keys `1`/`2`/`3`/`4` pick a specific shader; `Space` cycles. Without a key press, `VisualizerDirector` selects automatically.
3. **Audio source = WASAPI loopback + hand-rolled radix-2 FFT.** No external libraries.
4. **Source granularity = per output device.** A console picker at startup enumerates render endpoints; per-process capture is out of scope.

## Architecture

Three threads cooperate. Audio analysis runs on the **capture thread**, not the render thread, so beat/onset detection runs at audio rate and is independent of vsync.

```
┌─────────────────────────┐         ┌─────────────────────────┐
│  WASAPI capture thread  │         │   Main / render thread  │
│                         │         │                         │
│  IAudioCaptureClient    │         │  Window::poll_events    │
│   ↓ pull packet         │         │   ↓ key events          │
│  downmix stereo→mono    │         │  read latest_frame_     │
│   ↓ append to ringbuf   │  swap   │   ↓ FeatureFrame        │
│  if window full:        │ ──────► │  VisualizerDirector     │
│    Hann + FFT           │         │   ↓ VisualState         │
│    bands + flux + RMS   │         │  (optional) override    │
│    mutex-write →────────┴─────────┤  shader from key state  │
│                                   │   ↓                     │
│                                   │  VisualRenderer::render │
└───────────────────────────────────┴─────────────────────────┘
```

### Threading discipline

- Single producer (`LiveCapture::capture_loop_`), single consumer (main loop). The shared `FeatureFrame` lives inside `LiveAnalyzer::latest_frame_` and is protected by `frame_mutex_`. Both `analyze_()` (writer) and `latest()` (reader) take the lock; the writer holds it long enough to assign the struct's fields, the reader holds it long enough for a struct copy (~64 bytes). No "atomic swap" — the only synchronization primitive is the mutex.
- The capture thread owns its own `std::thread` and `std::atomic<bool> running_` flag for clean shutdown.
- COM (`CoInitializeEx(nullptr, COINIT_MULTITHREADED)`) is initialized **on the capture thread**, not the main thread. WASAPI requires per-thread COM init.
- No allocations in the capture hot loop after `start()` returns. Ring buffer, FFT scratch, twiddle tables are all pre-sized.

### Module boundaries

| Unit | Responsibility | Depends on |
|---|---|---|
| `audio::FFT` | Radix-2 Cooley-Tukey, real input, in-place. | `<vector>`, nothing platform-specific |
| `audio::LiveAnalyzer` | Window + FFT + 6 spectrum bands + spectral flux + RMS + smoothing. Owns the latest `FeatureFrame`. | `audio::FFT`, `audio::FeatureFrame` |
| `audio::LiveCapture` | WASAPI device enumeration, loopback session, capture thread, ring buffer, downmix. | `audio::LiveAnalyzer`, Windows headers |
| `render::Window` (modified) | Adds key-press queue polled from `WM_KEYDOWN`. | unchanged otherwise |
| `App` (modified) | Console device picker; loop reads `LiveCapture::latest()` instead of `FeatureBank::sample()`; key state forces shader override. | `LiveCapture`, `Window` |

`FeatureBank`, `Conductor`, `ScoreProcessor`, `CommandMatcher`, and `EventScheduler` remain in the codebase. `App` declares them as before but does not call them in the live-audio loop body. This preserves the file format parser and gameplay logic for future reuse without dead-code-removal churn now.

## Components

### `src/audio/fft.hpp` / `fft.cpp` (~80 lines)

```cpp
namespace sonividens::audio {

class FFT {
public:
    explicit FFT(std::size_t size);     // size must be power of 2
    // Output length is size/2 + 1 (DC through Nyquist inclusive).
    void forward_real(std::span<const float> input,
                      std::span<float>        magnitudes);
    static bool self_test();            // runs at startup
private:
    std::size_t           size_;
    std::vector<float>    twiddle_cos_, twiddle_sin_;
    std::vector<float>    real_, imag_;
    std::vector<unsigned> bit_reverse_;
};

} // namespace sonividens::audio
```

`forward_real` implements iterative Cooley-Tukey on pre-bit-reversed data with pre-computed twiddle factors. Output is `sqrt(re² + im²)` for bins `0..N/2` inclusive (length `N/2 + 1`). Downstream sizing (`magnitudes_`, `prev_magnitudes_`, band-bin mapping) uses the same length.

`self_test()` synthesizes 1024 samples of a 1 kHz sine at 48 kHz and asserts the peak magnitude bin is index `21 ± 1` (since `1000 / (48000/1024) ≈ 21.33`). Returns `false` on mismatch; `App::run()` aborts with exit code 2 when this happens.

### `src/audio/live_analyzer.hpp` / `live_analyzer.cpp` (~120 lines)

```cpp
class LiveAnalyzer {
public:
    LiveAnalyzer(std::uint32_t sample_rate,
                 std::size_t   window_size = 1024,
                 std::size_t   hop_size    = 256);
    bool push_sample(float mono_sample);     // true when a new analysis fired
    [[nodiscard]] FeatureFrame latest() const;
private:
    void analyze_();
    std::uint32_t        sample_rate_;
    std::size_t          window_size_, hop_size_;
    std::vector<float>   buffer_;             // ring of window_size_ samples
    std::size_t          write_idx_ = 0;
    std::size_t          since_last_hop_ = 0;
    std::vector<float>   hann_window_;
    std::vector<float>   magnitudes_, prev_magnitudes_;  // length N/2 + 1
    FFT                  fft_;
    mutable std::mutex   frame_mutex_;
    FeatureFrame         latest_frame_ {};
    // Per-band smoothing state (one float per FeatureFrame.bands field)
    float sub_bass_smooth_ = 0, bass_smooth_ = 0, low_mid_smooth_ = 0;
    float mid_smooth_      = 0, presence_smooth_ = 0, high_smooth_ = 0;
    float onset_smooth_    = 0, beat_smooth_ = 0;
};
```

#### Output contract — fields populated each `analyze_()` cycle

`latest()` returns a `FeatureFrame` with these fields written; nothing else is touched:

| Field | Source | Range / unit |
|---|---|---|
| `bands.sub_bass`  | smoothed | normalized 0..~1 |
| `bands.bass`      | smoothed | normalized 0..~1 |
| `bands.low_mid`   | smoothed | normalized 0..~1 |
| `bands.mid`       | smoothed | normalized 0..~1 |
| `bands.presence`  | smoothed | normalized 0..~1 |
| `bands.high`      | smoothed | normalized 0..~1 |
| `rms`             | time-domain `√mean(buf²)` | linear, 0..~1 |
| `onset_strength`  | smoothed positive spectral flux | normalized 0..~1 |
| `beat_strength`   | heavily smoothed `onset_strength` | normalized 0..~1 |
| `spectral_flux`   | raw (pre-smoothing) positive flux for the most recent hop | normalized 0..~1 |
| `time_seconds`    | left at default `0.0` | (`VisualizerDirector` already takes time as a separate argument; the frame's own `time_seconds` is unused in the live path) |

Each band's raw value is computed as `sqrt(Σ |X[k]|² for k in band)`, where the sum runs over FFT bins whose centre frequency lies in the band's Hz range. After computing the raw value, normalize by dividing by the band's bin count (so all bands are comparable in scale 0..~1 regardless of how wide their Hz range is) and clamp to `[0, 1]`.

Band Hz ranges (centre-frequency mapping uses `f = k * sample_rate / N`):

| `FeatureFrame.bands` field | Hz range |
|---|---|
| `sub_bass`  |   20 –   60 |
| `bass`      |   60 –  250 |
| `low_mid`   |  250 –  500 |
| `mid`       |  500 – 2000 |
| `presence`  | 2000 – 4000 |
| `high`      | 4000 – 20000 |

`spectral_flux` (raw, before smoothing): `Σ max(0, mag[i] - prev_mag[i]) / (N/2 + 1)`.
`onset_strength`: `spectral_flux` passed through asymmetric smoothing (table below).
`beat_strength`: `onset_strength` passed through heavier smoothing.
`rms`: `sqrt((1/N) · Σ buffer_[i]²)` over the current 1024-sample window.

Smoothing constants — applied **per field**, asymmetric attack/decay:

| Field | α (rising, when new > prev) | α (falling, when new ≤ prev) |
|---|---|---|
| `bands.sub_bass`  | 0.30 | 0.15 |
| `bands.bass`      | 0.30 | 0.15 |
| `bands.low_mid`   | 0.40 | 0.25 |
| `bands.mid`       | 0.40 | 0.25 |
| `bands.presence`  | 0.55 | 0.35 |
| `bands.high`      | 0.55 | 0.35 |
| `onset_strength`  | 0.70 | 0.15 |
| `beat_strength`   | 0.20 | 0.10 |

Update rule: `s ← α · new + (1 − α) · s`, with `α = α_rising` when `new > s`, else `α = α_falling`.

The visualizer (`VisualizerDirector::evaluate`) reads `frame.bands.*` directly and *itself* combines them into its internal `bass_energy = (sub_bass + bass) * 0.75`, `mid_energy = (low_mid + mid + presence)/3`, `high_energy = bands.high`. The analyzer **does not** populate any aggregated energy field — it only writes the six per-band fields above. This keeps the visualizer's existing combining logic intact.

### `src/audio/live_capture.hpp` / `live_capture.cpp` (~180 lines)

```cpp
struct AudioDeviceInfo {
    std::wstring id;
    std::string  friendly_name;
    bool         is_default;
};

class LiveCapture {
public:
    LiveCapture();
    ~LiveCapture();
    static std::vector<AudioDeviceInfo> enumerate_render_devices();
    bool start(const std::wstring& device_id = L""); // empty → eConsole default
    void stop();
    [[nodiscard]] FeatureFrame latest() const;
    [[nodiscard]] bool is_active() const;
private:
    void capture_loop_();
    std::unique_ptr<LiveAnalyzer> analyzer_;
    std::thread        thread_;
    std::atomic<bool>  running_ {false};
    std::atomic<bool>  active_  {false};
    void* audio_client_   = nullptr;   // IAudioClient*
    void* capture_client_ = nullptr;   // IAudioCaptureClient*
    std::uint32_t sample_rate_ = 48000;
    std::uint16_t channels_    = 2;
    bool          input_is_float_ = true; // detected from mix format
};
```

`start()` flow:

1. `CoInitializeEx` on the capture thread (deferred until `capture_loop_` begins).
2. `IMMDeviceEnumerator::GetDevice(device_id)` if non-empty, else `GetDefaultAudioEndpoint(eRender, eConsole)`.
3. `IAudioClient::GetMixFormat` → record `sample_rate_`, `channels_`, and whether the format is `WAVE_FORMAT_IEEE_FLOAT` or `WAVE_FORMAT_PCM` (16-bit). `WAVEFORMATEXTENSIBLE` SubFormat GUIDs handled.
4. `IAudioClient::Initialize` with `AUDCLNT_STREAMFLAGS_LOOPBACK`, `hnsBufferDuration = 200 ms`.
5. Get `IAudioCaptureClient`, instantiate `LiveAnalyzer(sample_rate_)`.
6. `IAudioClient::Start()`, set `running_ = true`, set `active_ = true`.

`capture_loop_` polls every 5 ms (`Sleep(5)` between iterations):

1. `IAudioCaptureClient::GetBuffer` → `(ptr, num_frames, flags)`.
2. For each frame, downmix to mono = average of all channels, convert to `float` if input is 16-bit PCM.
3. Push each mono sample into `analyzer_->push_sample()`.
4. `IAudioCaptureClient::ReleaseBuffer(num_frames)`.
5. On `AUDCLNT_E_DEVICE_INVALIDATED` or other unrecoverable HRESULT: `active_ = false`, exit the loop.

`stop()` sets `running_ = false`, joins the thread, releases all WASAPI interfaces, and `CoUninitialize`.

`latest()` forwards to `analyzer_->latest()`. When `active_` is false, returns a zeroed `FeatureFrame` (idle visuals).

### `src/render/window.hpp` / `window.cpp` (small additions)

```cpp
// New public API on Window:
[[nodiscard]] bool was_key_pressed(int vkey);   // pops from internal queue
```

`window_proc` populates a small mutex-protected `std::deque<int>` of vkeys on `WM_KEYDOWN`. `was_key_pressed` searches the deque, removes the first match, returns true. The implementation is naive (linear search) — at most a handful of keys queued per frame, the cost is irrelevant.

The user-data pointer pattern stays as-is, but switches from `bool*` to a small `WindowState` struct holding both `should_close` and the key queue. The deque survives across frames if the main loop doesn't drain it; a `clear_key_queue()` is exposed for cleanliness.

### `src/app.cpp` / `app.hpp` changes

`App` adds:

```cpp
audio::LiveCapture                    live_capture_;
std::optional<render::VisualShaderId> shader_override_;
```

A small helper for cycling lives in `render/visualizer.hpp`:

```cpp
namespace sonividens::render {
[[nodiscard]] VisualShaderId next_shader(VisualShaderId current);
// Order: PixelMosaic → AuroraRibbon → BloomTunnel → CRTScope → PixelMosaic
} // namespace sonividens::render
```

`App::run()`:

1. Run `audio::FFT::self_test()`. Abort on failure.
2. `Window::init()`, `VisualRenderer::init()` (unchanged).
3. Enumerate render devices, print numbered list to `stdout` with default marked, prompt for selection via `std::getline(std::cin, line)`. Empty / unparseable → default endpoint. Selected `device_id` passed to `live_capture_.start(...)`.
4. If `start()` returns false, log a warning and continue. The loop reads zero `FeatureFrame`s; visuals remain idle but the window still renders.
5. Main loop:
   ```cpp
   while (!window_.should_close()) {
       window_.poll_events();
       const auto frame  = live_capture_.latest();
       auto       visual = visualizer.evaluate(frame, /*section=*/nullptr,
                                               /*time=*/elapsed_seconds_);

       // Space cycles. If no override is active yet, seed the cycle from
       // whatever the auto-selector picked this frame, then advance once.
       if (window_.was_key_pressed(VK_SPACE)) {
           const auto base = shader_override_.value_or(visual.shader);
           shader_override_ = render::next_shader(base);
       }
       if (window_.was_key_pressed('1')) shader_override_ = VisualShaderId::PixelMosaic;
       if (window_.was_key_pressed('2')) shader_override_ = VisualShaderId::AuroraRibbon;
       if (window_.was_key_pressed('3')) shader_override_ = VisualShaderId::BloomTunnel;
       if (window_.was_key_pressed('4')) shader_override_ = VisualShaderId::CRTScope;
       if (window_.was_key_pressed('0')) shader_override_.reset();   // back to auto

       if (shader_override_) visual.shader = *shader_override_;

       renderer_.render(visual, window_.width(), window_.height());
       window_.swap_buffers();
       Sleep(16);
   }
   ```
6. `live_capture_.stop()` on exit (also handled by destructor).

`elapsed_seconds_` is a wall-clock timer (`QueryPerformanceCounter`) that drives `u_time` for shaders. The conductor is no longer in the path.

The conductor / scheduler / scoring / matcher members stay declared on `App` but are not touched in the loop body. No `if (false)` guards — just removed call sites. They can be reintroduced (or moved to a separate `App` mode) later.

### `CMakeLists.txt`

Add sources:

```cmake
src/audio/fft.cpp
src/audio/live_analyzer.cpp
src/audio/live_capture.cpp
```

Add Windows libraries:

```cmake
target_link_libraries(sonividens PRIVATE
  opengl32.lib user32.lib gdi32.lib
  ole32.lib mmdevapi.lib)   # COM + WASAPI
```

`Avrt.lib` (thread priority) is not used; the capture thread runs at default priority. If glitching shows up under load, MMCSS can be added later.

## Data flow (one analysis cycle)

```
WASAPI device                   capture thread                main thread (60 Hz)
──────────────                  ──────────────                ───────────────────
[mixed PCM packet]
  ~480 stereo float
  samples every                 GetBuffer → ptr,frames
  ~10 ms              ─────►    for each frame:
                                  mono = avg(channels)
                                  push_sample(mono)
                                    ↓
                                  buffer_[write_idx_++]
                                  if since_last_hop_ ≥ 256:
                                    analyze_()           ← every ~5.3 ms
                                      hann window
                                      FFT::forward_real
                                      sum |X|² per band
                                      flux = Σ max(0, m-m_prev)
                                      RMS = √mean(buf²)
                                      smooth all features
                                      mutex-write → latest_frame_
                                ReleaseBuffer
                                                          live_capture_.latest()
                                                            ↓ (mutex copy)
                                                          FeatureFrame
                                                            ↓
                                                          VisualizerDirector::evaluate
                                                            (section=nullptr → default branch)
                                                            ↓ VisualState
                                                          if shader_override_ active:
                                                            visual.shader = override
                                                            ↓
                                                          VisualRenderer::render
                                                          window_.swap_buffers
```

Window 1024 / hop 256 at 48 kHz → analysis updates every ~5.3 ms with ~21 ms latency per window. The 60 Hz render loop always sees fresh data.

## Error handling

| Failure | Detection | Behavior |
|---|---|---|
| `enumerate_render_devices()` returns empty | empty vector | Log "no audio output devices found"; skip live capture; render with zeroed `FeatureFrame` |
| User picks invalid index at prompt | parse failure / out of range | Use default endpoint (empty `device_id`) |
| `IAudioClient::Initialize` fails | `HRESULT != S_OK` | Log warning with `HRESULT`; retry once with default endpoint; on second failure fall through to idle visuals (keep window) |
| Capture thread loses device mid-run | `GetBuffer` returns `AUDCLNT_E_DEVICE_INVALIDATED` | Set `active_ = false`; thread exits cleanly; main thread sees zero frames and renders idle |
| FFT self-test fails at startup | peak bin not at expected index | `std::cerr` and exit code 2; window not created |
| Shader file missing | already handled in `VisualRenderer::init` | unchanged |
| User closes window | `WM_CLOSE` | `should_close_ = true`; main loop exits; `live_capture_.stop()` runs in `App` destructor |

Capture thread never throws. All failures set state and break out of the loop. The main thread holds no assumption that audio is flowing — it always renders.

## Testing

Three tiers, no external test framework:

**1. FFT self-test (in-process, every startup)**
- Synthesize 1024 samples of a 1 kHz sine at 48 kHz.
- Run `FFT::forward_real`.
- Assert the peak bin is `21 ± 1`.
- Logs `FFT self-test: OK` on success; aborts (exit 2) on failure.

**2. Offline analyzer test (`src/tests/analyzer_test.cpp`, optional CMake target `sonividens_tests`)**

Feeds synthetic waveforms through `LiveAnalyzer::push_sample` and asserts:

| Input | Expected `FeatureFrame` |
|---|---|
| 4096 samples of zeros | all bands ≈ 0; `rms` ≈ 0 |
| 4096 samples of 80 Hz sine | `bands.bass` is the largest band |
| 4096 samples of 8 kHz sine | `bands.high` is the largest band |
| 2048 samples zeros, then 2048 samples 1 kHz sine | `onset_strength` exceeds `0.1` within 2 hops of the transition |
| 4096 samples of pink noise (PRNG) | every band > 0.05; no band > 5× the median |

CMake wiring:

- New directory `src/tests/` (does not exist yet).
- New executable target `sonividens_tests` guarded by `option(sonividens_BUILD_TESTS "Build tests" OFF)`. Default build is unchanged; tests opt in via `cmake -S . -B build -Dsonividens_BUILD_TESTS=ON`.
- The test target compiles its own copy of `src/audio/fft.cpp` and `src/audio/live_analyzer.cpp` directly (alongside `src/audio/features.cpp` for the `FeatureFrame` definition) plus `src/tests/analyzer_test.cpp`. No shared object library — keeps the CMake graph trivial. The render layer, WASAPI, and main `App` are not linked in.
- The test target uses `assert()` and returns `EXIT_FAILURE` on first failure; no test framework dependency. CTest registration is optional and not part of this spec.

**3. Manual smoke test (checklist in `STATUS.md`)**

- Launch app; pick default device at prompt.
- Play a song in Spotify (or Chrome / YouTube).
- Confirm:
  - Bass-heavy passages → `BloomTunnel` engages automatically.
  - Quiet passages → `PixelMosaic`.
  - Pressing `1` / `2` / `3` / `4` switches shader manually; `Space` cycles.
  - Pressing `0` clears override; auto-selection resumes.
  - Unplug headphones during playback → no crash, visuals continue (now idle).
  - Close window → process exits cleanly within ~200 ms (no hang on `thread_.join()`).

## Documentation updates

After implementation:

- `README.md`: add a "Live audio mode" section describing device picker, key bindings, supported audio formats. Tick the Phase 2 roadmap item "Add live input mode with fallback visualization-only behavior."
- `STATUS.md`: list the new audio sources, document the manual smoke-test checklist.
- `CLAUDE.md`: add a paragraph under the architecture section describing the `audio/` live path and the threading model.

## Open questions

None at design time — all four scope decisions (visuals-only, manual cycle, hand-rolled FFT, per-device picker) were settled with the user during brainstorming on 2026-05-10.

## Out of scope (deferred)

- Per-process / per-app capture (Windows 10 build 20348+ process loopback API).
- Real-time tempo / beat tracking.
- Heuristic section detection.
- Linux WASAPI equivalent (PulseAudio / PipeWire monitor sources).
- Live mode switching at runtime (currently startup-only).
- MMCSS thread-priority boost for the capture thread.
- Compact binary baking format for the offline path (orthogonal to this work).

# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Build

```bash
cmake -S . -B build
cmake --build build
./build/sonividens
```

Direct g++ build on Windows (MinGW/MSYS2):

```bash
g++ -std=c++20 -Wall -Wextra -Wpedantic -Isrc \
  src/main.cpp src/app.cpp \
  src/audio/features.cpp src/audio/feature_bank.cpp \
  src/core/conductor.cpp src/core/scheduler.cpp \
  src/game/command.cpp src/game/scoring.cpp \
  src/render/visualizer.cpp src/render/gl.cpp \
  src/render/window.cpp src/render/renderer.cpp \
  -lopengl32 -luser32 -lgdi32 -o sonividens
```

Requires CMake 3.20+, a C++20 compiler, and the Windows SDK. No external package dependencies.

## Architecture

The app is layered: `core/` owns time, `audio/` owns baked data, `game/` owns gameplay, and `render/` owns display. `App` (src/app.cpp) wires them together in a 60 FPS loop. Data flows one direction — audio features shape both gameplay scheduling and visual uniforms, but neither layer knows about the other.

### core/ — deterministic timing

`Conductor` maintains a musical clock subdivided into beats/bars/subdivisions. Every tick emits a `MusicalTick` struct; gameplay logic consumes it. `correct_to_playback()` applies elastic drift correction rather than hard jumps. `EventScheduler` stores events keyed to absolute subdivision numbers and releases them via `pop_due()`.

### audio/ — offline feature import

`FeatureBank` loads `assets/demo_features.dat` (a plain-text format with `bpm`, `beat`, `section`, and `frame` directives), then interpolates a `FeatureFrame` for any query time. The runtime never analyzes audio live — it only reads pre-baked data. `FeatureFrame` carries RMS, beat/onset strength, spectral flux, and six spectrum bands.

### game/ — input and scoring

`CommandBuffer` is a fixed-capacity FIFO. `CommandMatcher` compares its tail against named `Syllable` patterns (e.g., Pata-Pata-Pata-Pon = "march"). `ScoreProcessor` evaluates timing accuracy against ideal subdivision times (windows: Perfect ±50ms, Great ±80ms, Good ±120ms), tracks combo, and manages fever state (accumulates points per hit, activates at threshold).

### render/ — Windows OpenGL renderer

`Window` creates a Win32 HWND and an OpenGL context via `wglCreateContext`. `gl.hpp`/`gl.cpp` manually load all OpenGL 2.0+ function pointers (no GLAD/GLEW) using `wglGetProcAddress` with a fallback to `GetProcAddress("opengl32.dll")`. `VisualRenderer` compiles four fullscreen-quad fragment shader programs at startup from `assets/shaders/`. `VisualizerDirector` maps `FeatureFrame` + current `SectionMarker` → `VisualState` (shader selection + 11 named uniforms).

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

### Shader contract

All four shaders (`pixel_mosaic`, `aurora_ribbon`, `bloom_tunnel`, `crt_scope`) share the same uniform set: `u_resolution`, `u_time`, `u_beatPulse`, `u_bassEnergy`, `u_midEnergy`, `u_highEnergy`, `u_onsetStrength`, `u_pixelSize`, `u_warpAmount`, `u_bloomAmount`, `u_hueShift`, `u_vignette`. Section type drives shader selection and default parameter ranges.

## Linux

The CMakeLists.txt links `GL` and `X11` on Linux, but `render/gl.hpp` uses `WINAPI` in function-pointer typedefs outside the `#ifdef _WIN32` block. Linux compilation of the render layer will fail until those typedefs are guarded or replaced with `APIENTRY`/empty calling convention. The non-render modules (`core/`, `audio/`, `game/`) are portable.

## Demo feature file format

`assets/demo_features.dat` directives:
- `bpm <value>`
- `beats_per_bar <value>`
- `section <begin_s> <end_s> <type> <label>` — type is one of Intro/Verse/Chorus/Breakdown/Bridge/Outro
- `beat <time_s> <beat_index> <bar_index> <confidence>`
- `frame <time_s> <rms> <beat_strength> <onset_strength> <spectral_flux> <sub_bass> <bass> <low_mid> <mid> <presence> <high>`

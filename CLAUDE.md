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
  src/audio/fft.cpp src/audio/live_analyzer.cpp src/audio/live_capture.cpp \
  src/core/conductor.cpp src/core/scheduler.cpp \
  src/game/command.cpp src/game/scoring.cpp \
  src/render/visualizer.cpp src/render/gl.cpp \
  src/render/window.cpp src/render/renderer.cpp \
  src/render/attractors.cpp src/render/line_art.cpp src/render/geometry_visuals.cpp \
  src/render/epicycles.cpp src/render/harmonograph.cpp src/render/pendulum_fan.cpp \
  src/render/chladni.cpp src/render/phyllotaxis.cpp \
  src/render/math_visuals.cpp src/render/live_controls.cpp \
  src/render/reaction_diffusion.cpp src/render/field_texture.cpp src/render/field_visuals.cpp \
  src/render/spectrum_history.cpp \
  -lopengl32 -luser32 -lgdi32 -lole32 -lmmdevapi -o sonividens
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

### Geometry visuals (line-art pass)

Some visuals are not just a fullscreen fragment shader. For any id where `GeometryVisuals::handles(id)` is true, `VisualRenderer` draws the shared backdrop (`line_art_backdrop.frag`, tinted through `u_accent`). It then calls `GeometryVisuals::render`, which steps that visual's simulation and draws lines and point sprites through `LineArtRenderer` (`render/line_art.cpp`, `line_art.vert/.frag`, dynamic VBO, additive blending). Each visual is created lazily the first time it is shown, and only advances while on screen.

Strange attractors are data: an `AttractorSpec` in `render/attractors.cpp` holds the equations, the music-modulated parameter's chaotic band, framing, trail length, the boundary plane for sparks, and the hue. There are five: Halvorsen, Lorenz, Aizawa, Thomas and Dadras. Their live controls (`[ ] - = , . C T 0`: points, trail length, speed, palette, auto-rotation, reset) are a `GeometryControls` (`render/geometry_controls.hpp`) that App fills from the keyboard and passes down in `VisualUniforms::geometry`.

The math visuals (`fourier_epicycles`, `harmonograph`, `pendulum_fan`, `chladni_plate`, `phyllotaxis`) share the pass and the controls. Their simulations are portable classes: `EpicycleSystem`, `Harmonograph`, `PendulumFan`, `ChladniPlate` and `Phyllotaxis` in `render/epicycles.cpp`, `harmonograph.cpp`, `pendulum_fan.cpp`, `chladni.cpp` and `phyllotaxis.cpp`. `render/math_visuals.cpp` maps the audio onto them and builds the geometry.
- **Figure changes:** each visual changes figure on a bass hit from `visual_util::HitDetector` (`render/visual_util.hpp`), at most every 20 s. The Chladni plate's sand settles in about two seconds, so it may change every 10 s (`ChladniVisual::kDwell`). The detector rides the bass's troughs. `onset_strength` saturates near 1 on dense music, so a plain rising edge on it never re-arms.
- **Chladni sand:** each grain's drift toward the nearest node is capped at half the way there (`0.5 / |∇Z|²`). Without the cap, sand jumps across the nodal lines of the finest modes. `ChladniPlate::modes()` leaves out modes whose lines meet in a many-armed star, where sand heaps up instead of drawing lines.
- **Phyllotaxis:** a seed keeps its birth angle, so a new divergence angle reaches only the newborns and the new arrangement grows outward from the centre. The next birth angle is a double, wrapped to one turn: a float drifts visibly over thousands of seeds. Seeds draw with `LineMode::Seed`, a filled disc lit like a bead in `line_art.frag`.
- **Unused controls:** `control_use()` in `render/live_controls.cpp` lists the keys each visual uses, and what `[ ]` and `T` mean on it. App applies a key only where it is used, so a key a visual ignores never changes a shared setting behind the user's back, and logs `[controls] ...` lines from `describe_controls()`.
- **Tests:** a figure change must never make the pen jump, or move the seeds already born. `sonividens_math_visuals_test` checks this, along with the maths: m-fold symmetry, energy conservation, the normal modes, Chladni displacements and their symmetry, sand that settles and never crosses a line on a still plate, and Vogel packing along the Fibonacci and Lucas spiral counts.

### Field visuals (texture pass)

For any id where `FieldVisuals::handles(id)` is true, `VisualRenderer` calls `FieldVisuals::prepare` just before drawing the fullscreen quad. It updates that visual's field on the CPU (a simulation, or the spectrum's history), uploads it to a one-channel `FieldTexture` (`render/field_texture.cpp`: texture unit 0, linear filtering; the GL 1.1 texture calls need no function loading) and sets the visual's own uniforms. The renderer unbinds the texture after the draw. Like the geometry visuals, each is created the first time it is shown.

`reaction_diffusion` is the first. `GrayScott` (`render/reaction_diffusion.cpp`, portable) runs Karl Sims' discrete Gray–Scott model on a 256×144 grid with closed edges, and `advect()` adds the slow zoom and swirl that keep the pattern flowing outward. `assets/shaders/reaction_diffusion.frag` smooths the texture with a cubic B-spline and lights it as a height field.
- **Regimes:** `regime_rates(s)` is the path the music sweeps, spots (s = 0) to worms to coral (s = 1). Keep the rates inside `GrayScott`'s clamp band: outside it, the explicit step can blow up or the pattern dies out.
- **Speed:** B decays toward zero away from the pattern, and its tail used to sink into denormal floats, which made a frame 2.6× slower; `step_row` flushes it below `kFlush`. The row update takes restrict pointers so it vectorizes. Each frame's iterations stop at a 5 ms budget, and while the pattern grows in from its seeds, the rest of the budget goes to extra iterations, so no build stalls a frame.
- **Tests:** `sonividens_pattern_visuals_test` checks the mass balance (diffusion conserves A + B with closed edges), the flush, the advection's direction, and that every point on the regime path stays alive and that spots and coral look like themselves.

`spectrum_ridgeline` keeps the spectrum's recent history instead of a simulation. `SpectrumHistory` (`render/spectrum_history.cpp`, portable) is a ring of 128 rows of 256 byte heights, one ridge per row. Each new ridge rewrites a single texture row (`FieldTexture::upload_row`), and `u_head` tells the shader which row is the newest. `assets/shaders/spectrum_ridgeline.frag` walks the ridges front to back, drawing each one's line and then its opaque body, starting from the first ridge whose crest can reach the pixel.
- **Ridge shape:** the bands are mirrored about the middle (bass in the centre) and joined by a Catmull-Rom spline, clamped between the two bands it joins. Unclamped, the spline overshoots beside a plateau and notches the bass peak. The noise multiplies the ridge, so a quiet row stays nearly flat.
- **Controls:** `- =` set the number of lines (64 × the trail scale, 16 – 128), so `describe_controls()` prints `lines N` for it instead of the trail length.
- **Tests:** `sonividens_pattern_visuals_test` checks the ring's order and the ridge's shape, including smoothness across the middle, which a clamped index in place of the mirror would break, and the noise's bounds.

`Window` queues `WM_KEYDOWN` virtual keys (`was_key_pressed`) and `WM_CHAR` characters (`was_char_typed`, used for punctuation so it follows the keyboard layout). App calls `clear_input()` at the end of every frame, so a key nothing handles is dropped and never fires later. `AttractorSystem` integrates any spec with RK4. Keep each parameter band chaotic: Halvorsen with `a ≳ 1.65` is periodic, not chaotic. `sonividens_attractor_test` measures the Lyapunov exponent across every band, and a new kind needs an entry in its `kExpect` table.

## Linux

The CMakeLists.txt links `GL` and `X11` on Linux. `render/gl.hpp` uses `SONIVIDENS_GL_APIENTRY`, which is `WINAPI` on Windows and empty elsewhere, and `gl.cpp` loads through `glXGetProcAddressARB` off Windows. So everything in `render/` except `window.cpp` compiles on Linux, and can be driven headlessly with Mesa EGL (`EGL_PLATFORM=surfaceless`). The non-render modules (`core/`, `audio/`, `game/`) are portable.

## Demo feature file format

`assets/demo_features.dat` directives:
- `bpm <value>`
- `beats_per_bar <value>`
- `section <begin_s> <end_s> <type> <label>` — type is one of Intro/Verse/Chorus/Breakdown/Bridge/Outro
- `beat <time_s> <beat_index> <bar_index> <confidence>`
- `frame <time_s> <rms> <beat_strength> <onset_strength> <spectral_flux> <sub_bass> <bass> <low_mid> <mid> <presence> <high>`

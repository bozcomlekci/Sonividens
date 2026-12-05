# Sonividens status

This pass implemented the audio loopback and Windows OpenGL renderer integration.

## Files added
- `src/game/scoring.hpp`
- `src/game/scoring.cpp`
- `src/render/gl.hpp`
- `src/render/gl.cpp`
- `src/render/window.hpp`
- `src/render/window.cpp`
- `src/render/renderer.hpp`
- `src/render/renderer.cpp`

## Files updated
- `README.md`
- `CMakeLists.txt`
- `src/app.hpp`
- `src/app.cpp`

## Live audio mode (added 2026-05-10)

### Files added
- `src/audio/fft.{hpp,cpp}` — radix-2 Cooley-Tukey FFT with built-in self-test
- `src/audio/live_analyzer.{hpp,cpp}` — windowed FFT → 6 spectrum bands + RMS + flux/onset/beat
- `src/audio/live_capture.{hpp,cpp}` — WASAPI loopback capture thread with device enumeration
- `src/tests/fft_test.cpp`, `src/tests/analyzer_test.cpp` — opt-in offline tests
- `docs/superpowers/specs/2026-05-10-live-audio-visualizer-design.md`
- `docs/superpowers/plans/2026-05-10-live-audio-visualizer.md`

### Files updated
- `CMakeLists.txt` — new sources, `ole32.lib`/`mmdevapi.lib`, `SONIVIDENS_BUILD_TESTS` option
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

## Mandelbrot Fractal update (added 2026-05-12)

### Files added
- `assets/shaders/mandelbrot_2d.frag` — classic 2D Mandelbrot with bass-driven zoom
- `assets/shaders/mandelbrot_3d.frag` — raymarched Mandelbulb with reactive power and rotation

### Files updated
- `src/render/visualizer.hpp` — replaced `JuliaFractal` with `Mandelbrot2D` and `Mandelbrot3D`
- `src/render/visualizer.cpp` — updated shader mapping and cycling logic
- `src/render/renderer.cpp` — updated shader loading loop
- `README.md`, `SHADERS.md` — updated visualization list and descriptions

### Files removed
- `assets/shaders/julia_fractal.frag`

## Implementation details
- **ScoreProcessor**: Evaluates input timing accuracy (Perfect, Great, Good, Miss) against the musical grid provided by the Conductor.
- **Combo Tracking**: Increments on successful command matching.
- **Fever State**: Tracks fever points based on accuracy and activates a fever state once a threshold is reached.
- **Simulation**: `App` now reports accuracy per input, running combo counts, and fever progress.

## Validation
The prototype was rebuilt and run. The output confirms that inputs are correctly scored as "PERFECT" on the beat, the combo increments upon matching "march" and "attack" sequences, and fever progress increases toward 1.0.

## Runtime excerpt
```text
t=1.503 bar=0 beat=3 sub=0 ... input=PON PERFECT command=march combo=1 fever=0.20
...
t=3.500 bar=1 beat=3 sub=0 ... input=PON PERFECT command=attack combo=2 fever=0.40
```

## Geometry visuals: shared engine + Halvorsen attractor (added 2026-12-05)

This visual is modelled on Mathelirium's *Music of Mathematics* episode 3: five points trace the Halvorsen attractor, and each boundary crossing fires a spark. It is built on a shared engine that later attractors and line-art visuals reuse.

### Files added
- `src/render/attractors.{hpp,cpp}`: portable RK4 engine driven by an `AttractorSpec` per attractor (equations, chaotic parameter band, framing, boundary plane, palette). It handles trails for up to 12 leads, dust, sparks and auto-framing
- `src/render/line_art.{hpp,cpp}`: shared GL renderer for lines and point sprites (dynamic VBO, additive blending, palettes, orbit view)
- `src/render/geometry_visuals.{hpp,cpp}`: `AttractorVisual` (the audio → simulation mapping and geometry building) and the `GeometryVisuals` manager, which creates each visual lazily
- `assets/shaders/line_art.{vert,frag}`, `assets/shaders/line_art_backdrop.frag`
- `src/tests/attractor_test.cpp`: covers the equations, RK4 order, a positive Lyapunov exponent across each parameter band, warm-up, boundedness, dust spread, sparks, determinism and clamping
- `docs/previews/halvorsen_attractor.jpg`

### Files updated
- `src/render/visualizer.{hpp,cpp}`: `HalvorsenAttractor` sits between `mandelbrot_3d` and `audio_sphere_earth` in the cycle
- `src/render/renderer.{hpp,cpp}`: loads the line-art program, tints the backdrop with `u_accent` and draws the geometry after it. Asset lookup was factored into `read_asset()`
- `src/render/gl.{hpp,cpp}`:
  - loads `glUniform3f` and `glUniformMatrix3fv`
  - adds the `GL_DYNAMIC_DRAW`, `GL_PROGRAM_POINT_SIZE` and `GL_POINT_SPRITE` constants
  - replaces `WINAPI` with `SONIVIDENS_GL_APIENTRY`, so the render layer apart from `window.cpp` compiles on Linux
- `CMakeLists.txt` (new sources, `sonividens_attractor_test`), `README.md`, `SHADERS.md`, `CLAUDE.md`

### Verification
- `sonividens_attractor_test` passes on Linux.
- The changed files pass a syntax check against the Windows headers with MinGW.
- Every shader compiles and renders without GL errors under Mesa (llvmpipe, 4.5 compatibility profile) through a headless EGL harness, including transparent mode.
- **Not yet done:** an MSVC build and a check on a real Windows GPU. `dist/` has **not** been rebuilt.

### Manual smoke checklist
- [ ] ←/→ reaches `halvorsen_attractor` after `mandelbrot_3d`.
- [ ] Music makes the flow surge on kicks, and sparks flare at crossings.
- [ ] Left-drag rotates the attractor, with momentum.
- [ ] `B` (background off) shows the attractor floating on the desktop.

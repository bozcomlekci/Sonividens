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

## Four more attractors: Lorenz, Aizawa, Thomas, Dadras (added 2026-12-05)

Each attractor gets its own place in the ←/→ cycle after `halvorsen_attractor`, its own palette, and a music-modulated parameter band that is verified chaotic.

### Parameter bands
Most textbook parameters are periodic or only weakly chaotic, so each band comes from Lyapunov scans in double precision, using several seeds, at fine resolution:

| Attractor | Modulated | Band | Lowest Lyapunov in band | Notes |
|-----------|-----------|------|-------------------------|-------|
| Lorenz    | ρ | [26, 36] | 0.83 | periodic windows start near ρ ≈ 99 |
| Aizawa    | e | [0.146, 0.169] | 0.09 | periodic at e = 0.175 and 0.26; a, c, d, f all have windows near their defaults |
| Thomas    | b | [0.045, 0.066] | 0.076 | b ≈ 0.044, 0.070, 0.073, 0.080, 0.095 are (near-)periodic; b ≥ 0.103 mostly periodic |
| Dadras    | c | [1.86, 2.30] | 0.42 | periodic window at c ≈ 1.830–1.842 |

### Engine changes
- `AttractorSpec::trail_time`: the attractor time the drawn trails cover. It is set per attractor, because Thomas needs long trails to show its channels while Lorenz needs short ones.
- Framing uses the 99th percentile of distances over the dust and a subsample of every trail. Dust alone under-framed Dadras, whose dust crowds a dense core while its trails reach far out. `kFill` went from 0.82 to 0.88, which keeps Halvorsen's on-screen size.

### Test changes
- **RK4 order:** now measured on the local error of one step against two half steps, averaged over 50 points on the attractor. Each attractor uses a step large enough to clear float round-off, where the error must shrink about 32x per halving. The old global-error check at 5x the production step was masked by round-off for Aizawa, Thomas and Dadras. A new check confirms the production step's local error is negligible.
- **Dust spread:** now measured against the cells the trails visit (dust lies on them and covers more than 30%) rather than a fixed cell count, which failed for thin attractors. Periodicity is the Lyapunov test's job.
- **Equation spot checks** for all four.

### Verification
- `sonividens_attractor_test` passes. The lowest Lyapunov exponents measured in each band are Lorenz 0.83, Aizawa 0.097, Thomas 0.091 and Dadras 0.49.
- All five attractors render headlessly under Mesa with no GL errors.
- **Not yet done:** an MSVC build and a check on a real Windows GPU. `dist/` has **not** been rebuilt.

### Manual smoke checklist
- [ ] → from `halvorsen_attractor` steps through Lorenz, Aizawa, Thomas, Dadras, then the Earth.
- [ ] Each attractor surges with the bass and stays framed while rotating.

## Attractor controls (added 2026-12-05)

Live keyboard controls for the five attractors:
- `[` / `]`: number of points, 1–12
- `-` / `=`: trail length, ¼×–2×
- `,` / `.`: flow speed, ¼×–4×
- `C`: palette (native, rainbow, fire, ice, aurora, mono)
- `T`: auto-rotation
- `0`: reset

The settings are shared by all five attractors, and the keys only act while an attractor is on screen.

### Files added
- `src/render/geometry_controls.hpp`: `GeometryControls` (state, steps, clamping, reset) and the palette table; portable and header-only.
- `docs/previews/attractor_rainbow.jpg`

### Files updated
- `src/render/visualizer.hpp`: `VisualUniforms::geometry` carries the controls.
- `src/render/geometry_visuals.{hpp,cpp}`:
  - the controls drive lead count, trail length, speed, palette and auto-rotation
  - the backdrop halo follows the palette
- `src/render/line_art.{hpp,cpp}`, `assets/shaders/line_art.{vert,frag}`: a rainbow palette that colours by the angle round the attractor's axis. A per-lead rainbow mixed additively to white, so the colour now follows position instead.
- `src/render/window.{hpp,cpp}`:
  - a `WM_CHAR` queue with `was_char_typed()`, so punctuation keys follow the keyboard layout
  - `clear_input()`, called by App at the end of every frame. Previously, keys nothing handled stayed queued forever, and a key pressed on one visual could fire later on another.
- `src/app.{hpp,cpp}`: `handle_geometry_keys_()` applies the keys and logs the settings, e.g. `[attractor] points 5 | trails 1.00x | speed 1.00x | palette native | auto-rotate on`.
- `src/tests/attractor_test.cpp`:
  - control stepping, clamping, palette cycling and reset
  - every attractor's trail ring holds the longest trail the controls allow
- `README.md`, `SHADERS.md`, `CLAUDE.md`

### Verification
- `sonividens_attractor_test` passes.
- All five attractors render headlessly under Mesa with no GL errors across lead counts 1/5/12, every palette, and the trail and speed extremes.
- `app.cpp` and the window code pass a syntax check against the Windows headers with MinGW. That check needs the two existing GCC-only default-argument errors patched out locally: `scoring.hpp:29` and `window.hpp:36`, which MSVC accepts.
- **Not yet done:** an MSVC build and a keyboard check on Windows.

### Manual smoke checklist
- [ ] On an attractor, `[` / `]` change the number of glowing heads, and the console logs the settings.
- [ ] `-` / `=` and `,` / `.` visibly change trail length and speed; `0` restores the defaults.
- [ ] `C` cycles through the six palettes, and the backdrop halo follows.
- [ ] `T` stops the slow spin, and dragging still rotates.
- [ ] On a non-attractor visual, the keys only print a hint.

## Math visuals: Fourier epicycles, harmonograph, double-pendulum fan (added 2026-12-05)

Three new geometry visuals follow `dadras_attractor` in the ←/→ cycle. They use the attractors' line-art renderer, backdrop and live controls:
- `fourier_epicycles`: a chain of up to 48 circles, sized live by the spectrum, draws m-fold stars, polygons and flowers.
- `harmonograph`: a 3D rotary harmonograph. Its rosettes precess with the mids and spiral inward when the music drops.
- `pendulum_fan`: up to 48 double pendulums released together, which chaos peels apart.

A bass hit (`visual_util::HitDetector`) changes the figure, ratio or pendulum fan after it has shown for at least 20 s; without hits, the change comes after 60 s.

### Files added
- `src/render/epicycles.{hpp,cpp}`: `EpicycleSystem`. It covers the m-fold frequency families, the three figure styles, crossfades between figures and circle counts, the chain, and the pen trail.
- `src/render/harmonograph.{hpp,cpp}`: `Harmonograph`. Six damped oscillators (two circling pendulums, each with a z swing) and eight p : q ratio sets, with frequency glides, a smooth drive and evenly spaced trail samples.
- `src/render/pendulum_fan.{hpp,cpp}`: `PendulumFan`. RK4 double pendulums with kicks, an energy thermostat, and a resync that copies the trail too.
- `src/render/math_visuals.{hpp,cpp}`: `EpicycleVisual`, `HarmonographVisual` and `PendulumFanVisual`, which hold the audio mapping, framing and geometry for each visual.
- `src/render/visual_util.hpp`: helpers shared with the attractor visuals (`approach`, `frame_dt`, `lead_count`, `band_for_slot`, palette and accent selection), plus `HitDetector`.
- `src/tests/math_visuals_test.cpp`
- `docs/previews/fourier_epicycles.jpg`, `docs/previews/harmonograph.jpg`, `docs/previews/pendulum_fan.jpg`

### Files updated
- `src/render/visualizer.{hpp,cpp}`: three new ids between `dadras_attractor` and `audio_sphere_earth`, all on the line-art backdrop.
- `src/render/renderer.cpp`: loads them.
- `src/render/geometry_visuals.{hpp,cpp}`:
  - creates and draws the math visuals lazily
  - their backdrop accents
  - `describe()` for the console line
  - `uses_leads()` and `uses_auto_rotate()`: the harmonograph has no use for `[ ]`, and the pendulum fan has none for `T`
  - the helpers moved to `visual_util.hpp`
- `src/render/line_art.{hpp,cpp}`: `plane_view()` for flat figures.
- `src/app.cpp`:
  - The console line is now `[geometry] ...`, and names what `[ ]` controls on each visual, e.g. `circles 20` or `pendulums 20`.
  - A key the current visual ignores leaves the shared setting unchanged, and the console says so, e.g. `[geometry] harmonograph ignores [ ]`. Without this, the change would only show up later, on another visual.
- `CMakeLists.txt` (new sources, `sonividens_math_visuals_test`), `README.md`, `SHADERS.md`, `CLAUDE.md`

### Verification
- `sonividens_math_visuals_test` passes, and so do the attractor, FFT and analyzer tests.
- The new test fails when the code is deliberately broken:
  - an off-by-one epicycle frequency (226 failures)
  - a wrong gravity term in the pendulum (the energy and normal-mode checks)
  - unequal damping on one harmonograph circle ("the p circle stays round")
- On a synthetic 120 BPM track, the hit detector fires once per kick in the drops and never in the breakdown.
- All three render headlessly under Mesa with no GL errors:
  - at 1 and 12 control steps (4 and 48 circles or pendulums)
  - at the trail and speed extremes
  - in every palette
  - with the background off
- The changed files pass the MinGW syntax check against the Windows headers. The two existing default-argument errors are patched out locally for that check, as before.
- **Not yet done:** an MSVC build and a check on a real Windows GPU. `dist/` has **not** been rebuilt.

### Manual smoke checklist
- [ ] → from `dadras_attractor` steps through `fourier_epicycles`, `harmonograph` and `pendulum_fan`, then the Earth.
- [ ] Epicycles: the circles pulse with the spectrum, and with a steady beat the figure morphs into a new one about every 20 s.
- [ ] Harmonograph: the rosette precesses, swells in loud passages and spirals inward in quiet ones.
- [ ] Pendulum fan: the pendulums peel apart and flip over the top in loud passages, and a kick gathers them back together about every 20 s.
- [ ] `[` / `]` change the circle and pendulum counts four at a time, and the console names them.
- [ ] On the harmonograph, `[` / `]` log `harmonograph ignores [ ]`, and the attractors keep their point count. On the pendulum fan, `T` logs `pendulum_fan ignores T`.

## Pattern visual: reaction–diffusion, on a new texture path (added 2026-12-05)

`reaction_diffusion` follows `pendulum_fan` in the ←/→ cycle. It is Gray–Scott reaction–diffusion: the CPU steps the simulation, uploads it as a texture every frame, and a fragment shader lights it as glossy relief. The loudness picks the regime (spots when quiet, worms, coral in a full drop), the bass drives the growth and the outward flow, and bass hits seed new growth. It is the first visual on a new texture path, which the spectrum ridgeline will reuse.

### Files added
- `src/render/reaction_diffusion.{hpp,cpp}`: `GrayScott`, the simulation, portable. Iterations, advection (zoom and swirl), seeding, statistics and the byte conversion for the texture, plus `regime_rates()`, the spots → worms → coral path.
- `src/render/field_texture.{hpp,cpp}`: `FieldTexture`, a one-channel 8-bit texture on unit 0, uploaded whole or row by row.
- `src/render/field_visuals.{hpp,cpp}`: `FieldVisuals`, which creates the field visuals lazily, and `ReactionDiffusionVisual`, the audio mapping, step budget and uniforms.
- `src/render/live_controls.{hpp,cpp}`: `control_use()` (which keys each visual uses, and what `[ ]` and `T` mean on it) and `describe_controls()` (the console line). They replace `GeometryVisuals::describe()`, `uses_leads()` and `uses_auto_rotate()`.
- `assets/shaders/reaction_diffusion.frag`
- `src/tests/pattern_visuals_test.cpp`
- `docs/previews/reaction_diffusion.jpg`

### Files updated
- `src/render/visualizer.{hpp,cpp}`: the new id, between `pendulum_fan` and `audio_sphere_earth`.
- `src/render/renderer.{hpp,cpp}`: loads the shader; for a field visual, prepares the texture and uniforms before the draw and unbinds the texture after it.
- `src/app.cpp`: the controls go through `control_use()`, so `reaction_diffusion` takes `, .`, `C`, `T` (its swirl) and `0`, and ignores `[ ]` and `- =` with a console note. The console prefix is now `[controls]` instead of `[geometry]`.
- `src/render/visual_util.hpp`: `loudness()`, and the hit and figure-change constants that the math visuals and the new visual share.
- `src/render/gl.hpp`: `GL_CLAMP_TO_EDGE` and `GL_R8`.
- `CMakeLists.txt` (new sources, `sonividens_pattern_visuals_test`), `README.md`, `SHADERS.md`, `CLAUDE.md`

### Verification
- `sonividens_pattern_visuals_test` passes (0.4 s), and so do the math visuals, attractor, FFT and analyzer tests.
- The new test fails when the code is deliberately broken, in each of nine ways: no reaction term in A, absorbing edges, no flush, the turn or the zoom reversed, the regime path reversed, kill not removed, a seed that leaves A alone, column-major bytes.
- On the synthetic 120 BPM track, the smoothed loudness runs from 0.08 in the breakdown to 0.31 in the drops, which sweeps the whole regime path. The hit detector fires on every kick in the drops.
- Speed: B's decaying tail used to sink into denormal floats. Flushing it cut a frame's simulation from 4.1 to 1.5 ms at `-O2`. With the row update vectorized, it takes 0.7 ms at `-O3` (a CMake Release build with GCC), and the grow-in spreads about 80 ms of extra iterations over the first frames. An unoptimized build needs about 5 ms a frame, and the step budget caps it there.
- It renders headlessly under Mesa with no GL errors:
  - in every palette
  - at speed ¼× and 4×
  - with the swirl off
  - with the background off: 40% of the pixels are exactly the colour key, with no fringe
- The changed files pass the MinGW syntax check against the Windows headers. The two existing default-argument errors are patched out locally for that check, as before.
- **Not yet done:** an MSVC build and a check on a real Windows GPU. `dist/` has **not** been rebuilt.

### Manual smoke checklist
- [ ] → from `pendulum_fan` shows `reaction_diffusion`: the pattern grows in from seeds within about a second, then flows outward and swirls.
- [ ] Loud music grows branching coral; a breakdown breaks it into worms and spots within several seconds.
- [ ] The rims flash on the beat, and kicks seed new growth.
- [ ] `,` / `.` speed up and slow down the growth; `C` cycles the palettes; `T` stops the swirl; `[` / `]` log `reaction_diffusion ignores [ ]`.
- [ ] `B` (background off) leaves only the pattern on the desktop.
- [ ] Frame rate stays at 60 FPS on this visual.

## Field visual: spectrum ridgeline (added 2026-12-05)

`spectrum_ridgeline` follows `reaction_diffusion` in the ←/→ cycle. It shows the last few seconds of the spectrum as 64 stacked ridgelines in mild perspective. Each ridge is one moment's spectrum, mirrored with the bass in the middle and broken into jagged peaks, and its dark body hides the ridges behind it. New ridges rise in at the front and scroll back; the beat swells and flashes the front rows. It is the second visual on the texture path: the CPU keeps the history as a ring of texture rows and rewrites one row per new ridge.

### Files added
- `src/render/spectrum_history.{hpp,cpp}`: `SpectrumHistory`, portable. The ring of ridge rows, the ridge profile (mirrored bands joined by a clamped Catmull-Rom spline, compressed, under an envelope) and the noise that breaks it into peaks.
- `assets/shaders/spectrum_ridgeline.frag`
- `docs/previews/spectrum_ridgeline.jpg`

### Files updated
- `src/render/field_visuals.{hpp,cpp}`: `SpectrumRidgelineVisual`: the spectrum smoothing, the scroll, the row uploads and the uniforms. `FieldVisuals` handles both field visuals.
- `src/render/visualizer.{hpp,cpp}`: the new id, between `reaction_diffusion` and `audio_sphere_earth`.
- `src/render/renderer.cpp`: loads the shader.
- `src/render/live_controls.{hpp,cpp}`: the ridgeline takes `- =` (the number of lines, 16 – 128), `, .` (scroll speed), `C` and `0`, and ignores `[ ]` and `T`. The console line shows `lines N` in place of the trail length.
- `src/app.cpp`: the note for keys pressed on a visual without controls now names the field visuals.
- `src/tests/pattern_visuals_test.cpp`: history tests.
- `CMakeLists.txt` (the new source in the app and in `sonividens_pattern_visuals_test`), `README.md`, `SHADERS.md`, `CLAUDE.md`

### Verification
- `sonividens_pattern_visuals_test` passes, and so do the math visuals, attractor, FFT and analyzer tests.
- The history tests fail when the code is deliberately broken, in each of nine ways: the ring read backwards, a clamped index in place of the mirror, no compression, no envelope, no clamp on the spline, a linear bin spread, additive noise, jitter ignored, no flat start.
- Speed: a new ridge takes under 20 µs on the CPU even unoptimized, and 24 arrive a second at 1×.
- It renders headlessly under Mesa with no GL errors:
  - in every palette (rainbow colours by frequency)
  - with 16 and 128 lines
  - at speed 4×
  - with the background off: 80% of the pixels are exactly the colour key, with no blended fringe
- The changed files pass the MinGW syntax check against the Windows headers, with the two existing default-argument errors patched out locally, as before. That check also fails on `src/main.cpp`, unchanged since v1: it spells `__declspec` with one underscore (`_declspec`), which MSVC accepts and this MinGW does not.
- **Not yet done:** an MSVC build and a check on a real Windows GPU. `dist/` has **not** been rebuilt.

### Manual smoke checklist
- [ ] → from `reaction_diffusion` shows `spectrum_ridgeline`: a stack of near-flat lines that rises with the music.
- [ ] Bass makes the central peak; hi-hats and cymbals raise the sides and make the peaks jagged.
- [ ] The ridges scroll back smoothly, and the front rows swell on the beat.
- [ ] `-` / `=` change the number of lines (the console shows `lines N`); `,` / `.` the scroll speed; `C` cycles the palettes; `[` / `]` log `spectrum_ridgeline ignores [ ]`.
- [ ] `B` (background off) leaves only the lines on the desktop, with nearer ridges still hiding the ones behind.
- [ ] Frame rate stays at 60 FPS on this visual, at 128 lines too.

## Math visuals: Chladni plate and phyllotaxis (added 2026-12-05)

`chladni_plate` and `phyllotaxis` follow `pendulum_fan` in the ←/→ cycle, ahead of `reaction_diffusion`. Both are geometry visuals on the line-art pass, and both simulations are portable C++.
- `chladni_plate`: golden sand on a vibrating square plate gathers along the nodal lines of one of 33 modes. The brightness of the music (its spectral centroid) picks the mode. A bass hit, at most every 10 s, glides the lines into a new figure, and loudness, beats and highs shake the sand.
- `phyllotaxis`: a growing sunflower head on Vogel's model, coloured by spiral. The bass grows it, the mids twist it into arms, and the spectrum lights it from the core out to the rim. A bass hit, at most every 20 s, gives the newborn seeds another noble angle, so a new spiral pattern grows out from the centre.

### Files added
- `src/render/chladni.{hpp,cpp}`: `ChladniPlate`, portable. It holds:
  - the 33 modes
  - the displacement and its gradient, with the harmonics from a Chebyshev recurrence
  - the glide between modes
  - the sand: random hops scaled by the plate's motion, plus a capped drift toward the nodes
- `src/render/phyllotaxis.{hpp,cpp}`: `Phyllotaxis`, portable. It holds:
  - the noble angles and their spiral counts
  - the spiral ranks used for colour
  - the growing head: a ring of birth angles and families
- `docs/previews/chladni_plate.jpg`, `docs/previews/phyllotaxis.jpg`

### Files updated
- `src/render/math_visuals.{hpp,cpp}`: `ChladniVisual` and `PhyllotaxisVisual`, with the audio mapping and the geometry.
- `src/render/line_art.hpp`, `assets/shaders/line_art.frag`: a new draw mode, `LineMode::Seed`, a filled disc lit like a bead.
- `src/render/geometry_visuals.{hpp,cpp}`: create, tint and draw the two visuals.
- `src/render/visualizer.{hpp,cpp}`: the new ids, between `pendulum_fan` and `reaction_diffusion`.
- `src/render/renderer.cpp`: loads the backdrop for both.
- `src/render/live_controls.cpp`:
  - `[ ]` step 2,000 grains (2,000 – 24,000) or 250 seeds (250 – 3,000), and the console shows `grains N` or `seeds N`.
  - Both visuals ignore `- =`.
  - `T` spins the phyllotaxis; the Chladni plate ignores it.
- `src/tests/math_visuals_test.cpp`: 14 new tests.
- `CMakeLists.txt` (the new sources in the app and in `sonividens_math_visuals_test`), `README.md`, `SHADERS.md`, `CLAUDE.md`

### Verification
- `sonividens_math_visuals_test` passes, and so do the pattern visuals, attractor, FFT and analyzer tests.
- The new tests fail when the code is deliberately broken, in each of eighteen ways:
  - Chladni (9):
    - the sine recurrence's sign
    - the chain rule's ½ lost
    - the pair's sign flipped
    - no drift cap
    - drift away from the nodes
    - hops that ignore the plate's motion
    - no glide
    - a glide that never advances
    - new grains never placed
  - Phyllotaxis (9):
    - the wrong noble angles
    - the wrong spiral counts
    - `spirals_near` not picking the nearest count
    - unordered ranks
    - a new family that reaches the old seeds
    - a long gap that loses the angle
    - a radius linear in age
    - a twist not scaled by age
    - the angle stored after the step
- With the drift uncapped (plain `kDrift · h`), 53 and 16 grains jump across a nodal line on the two finest modes of a still plate.
- On the test track the spectral centroid runs from 0.15 to 0.63 (median 0.31), so the mapping from [0.15, 0.50] reaches every mode.
- Speed, for the sand of one frame at 60 FPS:
  - 10,000 grains (the default): 0.8 ms at `-O2`, 2.5 ms unoptimized
  - 24,000 grains: 2.2 ms at `-O2`, 6.3 ms unoptimized
  - a glide adds about 10%
  - the phyllotaxis head costs under 0.1 ms
- Both render headlessly under Mesa with no GL errors:
  - in the native and rainbow palettes, plus ice (Chladni) and fire (phyllotaxis)
  - with the fewest and the most grains and seeds
  - with the background off: 91% (Chladni) and 75% (phyllotaxis) of the pixels are exactly the colour key
- In a 50 s render of the test track, the plate showed five different figures in six sampled frames and was caught mid-glide in the sixth. The phyllotaxis grew new arrangements out from the centre after bass hits.
- The changed files pass the MinGW syntax check against the Windows headers, with the two existing default-argument errors patched out locally, as before. `src/main.cpp`'s `_declspec` still fails that check, unchanged since v1.
- **Not yet done:** an MSVC build and a check on a real Windows GPU. `dist/` has **not** been rebuilt.

### Manual smoke checklist
- [ ] → from `pendulum_fan` shows `chladni_plate`: the sand settles into a figure within a couple of seconds.
- [ ] A kick, once a figure has shown for 10 s, glides the lines into a new figure, and the sand follows them.
- [ ] Bright music (cymbals, vocals) picks finer figures, and bass-heavy passages coarser ones.
- [ ] Beats throw the sand off the lines for a moment.
- [ ] `[` / `]` change the sand by 2,000 grains (the console shows `grains N`); `-` / `=` and `T` log that the visual ignores them.
- [ ] → again shows `phyllotaxis`: an even golden sunflower growing from the centre.
- [ ] The mids twist it into arms and the bass speeds up its growth. A kick, once 20 s have passed, grows a new spiral pattern out from the centre.
- [ ] `[` / `]` change the seeds by 250; `T` stops the spin.
- [ ] `B` (background off) leaves only the sand or the seeds on the desktop.
- [ ] Frame rate stays at 60 FPS on both, at 24,000 grains too.

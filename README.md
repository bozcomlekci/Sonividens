# Sonividens

Sonividens is a cross-platform live audio visualizer. It captures playing audio via WASAPI loopback and uses the frequency data to drive real-time OpenGL shader displays. The design goal is to create responsive, high-performance visualizations.

## Get Sonividens (Windows 10 / 11)

### Recommended: build from source (10 minutes, always works)

Follow [**BUILD.md**](BUILD.md) — step-by-step for non-developers. It walks
through installing the free Visual Studio Build Tools, running two `cmake`
commands, and launching the app. No security prompts because Windows trusts
binaries you built yourself.

### Alternative: download the prebuilt binary

A packed release including the prebuilt executable and all shaders is available in `dist/Sonividens-Portable.zip`.

**[⬇ Download Sonividens-Portable.zip](https://github.com/bozcomlekci/Sonividens/raw/main/dist/Sonividens-Portable.zip)**

Extract the ZIP anywhere on your system and run `sonividens.exe`. The executable expects the `assets/` folder to be right next to it.
See [`dist/README.md`](dist/README.md) for the full controls reference and signature-verification command.

> ⚠️ **Caveat:** Sonividens is signed with a self-signed developer certificate,
> not a paid CA-issued one. On first launch Windows SmartScreen will show
> "Windows protected your PC" — click **More info → Run anyway**. If
> **Smart App Control** is enabled on your machine (default-on for some
> Windows 11 installs), it will block the binary outright with no override —
> use the build-from-source path above instead.

## Principles

1. Visual effects react cleanly to beat, energy, and musical section changes without random chaos.
2. Runtime code stays portable and low level, with clean seams for later backend swaps.
3. Offline analysis layers from the original prototype remain intact for future synchronization features, but the primary mode runs purely on live input.
4. Shader structure is minimal—just a fullscreen quad passing uniforms derived from audio features.

## Initial roadmap

### Phase 1 - Core runtime
- [x] Create repository structure and CMake build.
- [x] Define normalized audio feature data structures for offline or live sources.
- [x] Add deterministic event scheduler logic for future expansions.

### Phase 2 - Audio pipeline
- [x] Add song analysis import format with BPM, beats, bars, sections, RMS, and FFT bands.
- [x] Add runtime feature interpolation from baked data.
- [x] Add live input mode with WASAPI loopback capture and in-process FFT analyzer.

### Phase 3 - Platform layer
- [x] Add shader preset architecture for renderer integration.
- [ ] Abstract audio backend for non-Windows platforms.
- [ ] Abstract input backend.
- [ ] Validate desktop first, then handheld and console targets.

## Current architecture

### core/
- Original timing and scheduling codebase retained but not active in the live playback loop.

### audio/
- `live_capture.*` sets up a loopback thread to grab WASAPI mix buffer samples.
- `live_analyzer.*` processes windowed buffers using an in-process Radix-2 Cooley-Tukey FFT (`fft.*`).
- `features.*` defines portable feature types such as energy, onset strength, and spectrum bands.

## Visualizer layer

Sonividens ships twenty-three visualizations driven by live audio features.
Most are a single fullscreen fragment shader — no meshes, no models — so the
shader is the entire scene. The geometry visuals (the five attractors and the
five math visuals) instead draw glowing lines and point sprites over a
shared backdrop shader, and the field visuals (`reaction_diffusion` and
`spectrum_ridgeline`) shade data that the CPU uploads as a texture every
frame: a simulation, or the spectrum's recent history.
`VisualizerDirector` maps the audio
feature frame to a stable set of normalized uniforms (`u_bassEnergy`,
`u_midEnergy`, `u_highEnergy`, `u_onsetStrength`, `u_beatPulse`, the 32-bin
`u_spectrum[]` log-frequency array, the 64-sample CRT wave history, and per-
shader extras like `u_rotYaw`/`u_rotPitch` and `u_showBackground`). Shader
sources live in `assets/shaders/`.

### Visualizations (cycle order)

| # | Name | What it is |
|---|------|------------|
| 1 | `audio_sphere_transparent` | Raymarched 3D sphere with refraction, Beer–Lambert absorption, back-lit subsurface scattering, fresnel rim. **Default.** |
| 2 | `spectrum_bars`            | 32 log-frequency bars from ~30 Hz to ~16 kHz with peak-hold tips, glow, scanlines, and a reflection strip |
| 3 | `crt_scope`                | Audio-driven oscilloscope trace with 64-sample history, phase integration that only advances under signal, and CRT scanlines/grid |
| 4 | `pixel_mosaic`             | Chunky pixelated noise field driven by mid energy with onset-triggered hot pixels |
| 5 | `aurora_ribbon`            | Stacked sine ribbons crossing the canvas at multiple frequencies and angles, drifting with the warp uniform |
| 6 | `bloom_tunnel`             | Forward-motion tunnel with bloom that intensifies on beat |
| 7 | `kaleidoscope`             | Eight-petal radial fold over dense concentric rings + cross-hatching, drifting with mid energy |
| 8 | `plasma_field`            | Seven-sine interference field — frequencies modulated by every band so each kick/hat/vocal moves the pattern |
| 9 | `mandelbrot_2d`           | Audio-driven Mandelbrot set — dynamic zoom driven by bass, center-point exploration, and energy-reactive coloring |
| 10| `mandelbrot_3d`           | Raymarched Mandelbulb fractal — reactive power (shaping) by bass, rotation by mouse/time, and mid-energy glow |
| 11| `halvorsen_attractor`     | Halvorsen strange attractor ([after Mathelirium's *Music of Mathematics* ep. 3](https://x.com/mathelirium/status/2117513101905994233)) — five RK4-integrated points trace glowing trails over a 4,000-particle dust sheet; bass/onsets speed up the flow, mids reshape it, each point's brightness follows one spectrum band, and sparks flare when a point crosses the boundary plane. Mouse-rotatable |
| 12| `lorenz_attractor`        | Lorenz's butterfly (σ = 10, β = 8/3) on the same engine, in ember tones — mids sweep ρ from 28 to 36 and sparks flare whenever a point switches wings. Mouse-rotatable |
| 13| `aizawa_attractor`        | Aizawa attractor in cyan — points spiral around a sphere and climb its central tube; mids sweep `e` inside its narrow chaotic band and sparks flare as points rise through the middle. Mouse-rotatable |
| 14| `thomas_attractor`        | Thomas' cyclically symmetric attractor in its "labyrinth chaos" regime, in green — points wander a lattice of channels; mids sweep the damping `b`. Mouse-rotatable |
| 15| `dadras_attractor`        | Dadras attractor in magenta — a two-scroll bow-tie; mids sweep `c` from 1.90 to 2.30 and sparks flare as points cross between the scrolls. Mouse-rotatable |
| 16| `fourier_epicycles`       | Fourier epicycles in amber — a chain of rotating circles, each riding on the rim of the one before, draws a closed star, polygon or flower. The spectrum sets every circle's size live (low frequencies the big circles), bass and onsets turn them faster, and a bass hit morphs the figure into a new 3- to 8-fold one. Mouse-rotatable |
| 17| `harmonograph`            | 3D rotary harmonograph in rose — two damped pendulums circling against each other draw a (p + q)-pointed rosette. Mids detune it so it precesses, loudness and kicks pump the swings back up as they spiral in, and a bass hit glides in a new frequency ratio. Mouse-rotatable |
| 18| `pendulum_fan`            | A fan of double pendulums released a hair's breadth apart: they swing as one ribbon until chaos peels them apart. Loudness sets how wild they swing, bass hits kick them, and a later hit gathers them back into one. Mouse-rotatable |
| 19| `chladni_plate`           | Chladni figures in golden sand — grains on a square plate that vibrates in one of 33 of its modes hop where the plate moves and settle on the nodal lines, where it stands still. The brightness of the music (its spectral centroid) picks the mode: bright music, finer figures with more lines. A bass hit, at most every 10 s, glides the lines into a new figure and the sand follows them, while loud passages, beats and highs shake the sand off the lines and let it fall back. Mouse-rotatable |
| 20| `phyllotaxis`             | A growing sunflower head in leaf green: seeds born at the centre, each turned by the golden angle from the last, pack into interlocking spirals whose counts are Fibonacci numbers, coloured spiral by spiral. The bass makes it grow faster, the mids twist the spirals into sweeping arms, and the spectrum lights the seeds from the bass at the core to the highs at the rim. A bass hit, at most every 20 s, switches the newborn seeds to another noble angle, so a new spiral pattern grows outward from the centre. Mouse-rotatable |
| 21| `reaction_diffusion`      | Gray–Scott reaction–diffusion, shaded as glossy lit relief in teal with gold rims — two simulated chemicals grow into living patterns that flow outward from the centre and swirl. The loudness picks the regime: spots in quiet passages, worms, then branching coral in a full drop. Bass hits seed new growth and speed up the flow, the rims flash on the beat, and highlights sparkle with the highs |
| 22| `spectrum_ridgeline`      | The last few seconds of the spectrum as 64 stacked ridgelines, receding in mild perspective. Each ridge is one moment's spectrum, mirrored with the bass in the middle and the highs toward both sides, broken into jagged peaks, and each hides the ridges behind it. New ridges rise in at the front and scroll back; the beat swells and flashes the front rows, and the rainbow palette colours by frequency |
| 23| `audio_sphere_earth`       | Realistic earth: continent bitmap, biome shading, polar caps, cloud cover with shadows, off-axis sun, Rayleigh-blue atmosphere ring, terminator sunset band, night-side city lights |

## Live audio mode

The runtime captures whatever Windows is currently mixing via WASAPI
loopback. Spotify, Chrome, Discord, system sounds — anything routed through
the default render endpoint drives the shader uniforms in real time. No
microphone, no setup — just play audio on the same machine.

### Controls

While the window is focused:

| Key | Action |
|-----|--------|
| ← / → | Previous / next visualization (cycles with wrap-around) |
| `R`  | Random visualization |
| ↑ / ↓ | Audio sensitivity up / down (×1.25 step, range 0.25× – 4×) |
| `Q` / `E` | Window opacity down / up (0.1 step, range 0.20 – 1.00) |
| `B`  | Toggle shader background — when off, the supporting shaders paint background regions transparent so the subject floats on the desktop |
| `W`  | Toggle widget (borderless/topmost) mode |
| `F5` | Jump directly to the Earth sphere |
| `[` / `]` | Geometry visuals: fewer / more moving points (attractors 1 – 12; epicycle circles and pendulums 4 – 48; Chladni sand 2,000 – 24,000 grains; phyllotaxis seeds 250 – 3,000) |
| `-` / `=` | Geometry visuals: shorter / longer trails (¼× – 2× each visual's default); on `spectrum_ridgeline`, fewer / more lines (16 – 128) |
| `,` / `.` | Geometry and field visuals: slower / faster motion (¼× – 4×, on top of the music) |
| `C` | Geometry and field visuals: next palette — native, rainbow, fire, ice, aurora, mono |
| `T` | Geometry visuals: auto-rotation on / off; on `reaction_diffusion`, the swirl |
| `0` | Geometry and field visuals: reset the controls above |

These controls are shared by the five attractors, the five math visuals
(`fourier_epicycles`, `harmonograph`, `pendulum_fan`, `chladni_plate`,
`phyllotaxis`) and the two field visuals (`reaction_diffusion`,
`spectrum_ridgeline`), and act only while one of them is on screen. On the
epicycles and the pendulum fan, `[` / `]` add or remove four circles or
pendulums at a time; on the Chladni plate, 2,000 grains of sand; on the
phyllotaxis, 250 seeds. The harmonograph has a single pen and ignores them.
The Chladni plate and the phyllotaxis have no trails and ignore `-` / `=`;
`,` / `.` set how fast the sand moves and how fast the head grows. `T` turns
the epicycles slowly in their plane and spins the sunflower head; the
pendulum fan, whose gravity points down, and the Chladni plate, whose
figures are tied to its square edges, ignore it. `reaction_diffusion` has no
points or trails: `,` / `.` set how fast its pattern grows and flows, and `T`
stops its swirl.
`spectrum_ridgeline` uses `-` / `=` for how many lines it stacks (64 by
default), `,` / `.` for how fast they scroll back, and ignores `[` / `]` and
`T`. A key a visual
ignores leaves the shared setting unchanged. Every change is logged to the
console, e.g.
`[controls] circles 20 | trails 1.00x | speed 1.00x | palette native | auto-rotate on`.
The punctuation keys are read as typed characters, so they follow your
keyboard layout; `+`, `<`, `>` and the numpad `+` / `-` work too.

| Mouse | Action |
|-------|--------|
| Left-drag (main canvas) | Rotate the audio sphere, 3D fractal, or geometry visual (yaw + pitch, with momentum on release) |
| Right-drag              | Same as left-drag — useful when the cursor is near the top strip |
| Drag the top 22 px strip (borderless mode) | Move the window |
| Hover top-right corner  | Reveals the close button — click to exit |
| Resize the edges        | Resize the window (12 px hit zones at the borders / corners) |

The background-toggle (`B`) is wired in `audio_sphere_transparent`,
`audio_sphere_earth`, `crt_scope`, `spectrum_bars`, `mandelbrot_2d`,
`mandelbrot_3d`, the geometry visuals (the five `*_attractor`s and the
five math visuals), `reaction_diffusion` and `spectrum_ridgeline` —
shaders without a clean foreground/background split ignore it.

Supported audio formats: 32-bit float (Windows default mix format) and
16-bit PCM. Other formats (24-bit packed, etc.) currently produce silence;
extend `LiveCapture::capture_loop_` if you need them.

## Build

For step-by-step instructions aimed at first-time builders see
[**BUILD.md**](BUILD.md). The short version, once you have the Visual Studio
Build Tools and CMake installed:

```powershell
cmake -S . -B build
cmake --build build --config Release
.\build\Release\sonividens.exe
```

A direct `g++` build also works under MinGW/MSYS2:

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
./sonividens.exe
```

## Near-term next steps

1. Remove leftover rhythmic gameplay analysis modules.
2. Abstract audio backend to support macOS/Linux natively.
3. Optimize shader uniform passes.

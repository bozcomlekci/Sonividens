# Sonividens shader presets

Sonividens now includes a small preset-driven visualizer layer inspired by the way projectM and MilkDrop map audio analysis into pixel shaders.

## Goals
- Keep visuals reactive to beat, energy, onset, and song section.
- Stay pleasing instead of chaotic, so the screen can sit in the background.
- Support both vivid pixel-art scenes and fullscreen celebratory overlays.

## Presets

### pixel_mosaic
Use during intro or calmer passages. It uses soft pixelation, restrained palette pulsing, and radial ripples so the look feels intentional instead of noisy.

### aurora_ribbon
Use during verses and movement-heavy sections. It creates layered flowing bands that react to mids and treble while preserving legibility.

### bloom_tunnel
Use during choruses and big peaks. It leans into projectM-style tunnel motion and bloom, but keeps the color palette warm and controlled.

### crt_scope
Use during breakdowns or tactical moments. It behaves like a stylized oscilloscope with scanlines and a restrained glow.

### mandelbrot_2d
A classic 2D Mandelbrot explorer. It uses audio-driven zoom (bass) and center-point modulation to reveal high-detail regions. The palette reacts to mid energy and onsets.

### mandelbrot_3d
A raymarched Mandelbulb fractal. The power of the fractal (its "spikiness") is modulated by bass energy, while the overall glow and coloring react to mids and highs. Supports mouse rotation via `u_rotYaw` and `u_rotPitch`.

## Geometry visuals

These visuals are not a single fullscreen fragment shader. They draw the shared `line_art_backdrop.frag`, and then `GeometryVisuals` (`render/geometry_visuals.cpp`) draws glowing lines and point sprites on top with `line_art.vert/.frag` and additive blending. The draw modes are trails, dust streaks, dust dots, heads, sparks and guide lines. The simulations are plain C++ with no GL or Win32, so they build and test on any platform.

### halvorsen_attractor
The Halvorsen strange attractor, after Mathelirium's *Music of Mathematics* episode 3, which showed it with five moving points:

```
dx/dt = -a*x - 4*y - 4*z - y²
dy/dt = -a*y - 4*z - 4*x - z²
dz/dt = -a*z - 4*x - 4*y - x²
```

![Halvorsen attractor preview](docs/previews/halvorsen_attractor.jpg)

- **Five leads** are integrated with RK4 (`render/attractors.cpp`) and leave long trails that whiten toward their heads.
- **4,000 dust particles** ride the same flow as short streaks and dots, filling in the attractor's sheet.
- **Sparks** flare whenever a lead crosses the boundary plane perpendicular to the attractor's three-fold symmetry axis `(1,1,1)`. In the original, that crossing triggers a note; here it shows the moment.
- **Audio mapping:**
  - bass and onsets → integration speed
  - mids → `a`, swept within [1.30, 1.55]
  - beat → head size and trail glow
  - onsets and highs → spark strength
  - sub-bass / bass / low-mid / mid / presence+high → brightness of leads 0–4
- **Rotation:** the view spins slowly around the symmetry axis. Mouse drag adds yaw and pitch (`u_rotYaw`, `u_rotPitch`).
- **`a` range:** `a` is kept inside the chaotic band. For `a ≳ 1.65` (including the often-quoted 1.89) the flow settles onto a single periodic loop, and below about 1.2 it escapes to infinity. `sonividens_attractor_test` checks for a positive Lyapunov exponent across the whole band.
- **Transparent mode:** with the background toggled off, fragments overwrite the colour key rather than adding to it, and faint ones are dropped.

## Runtime mapping
The CPU-side `VisualizerDirector` maps imported audio features into renderer-friendly uniforms:
- `beat_pulse`
- `bass_energy`
- `mid_energy`
- `high_energy`
- `onset_strength`
- `pixel_size`
- `warp_amount`
- `bloom_amount`
- `hue_shift`
- `vignette`

This keeps shader code simple while allowing section-aware art direction.

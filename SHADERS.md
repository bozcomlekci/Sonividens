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

### lorenz_attractor, aizawa_attractor, thomas_attractor, dadras_attractor
Four more attractors on the same engine and with the same audio mapping as Halvorsen: bass and onsets drive the speed, mids sweep one parameter, spectrum bands set each lead's brightness, and sparks flare at a boundary plane. Each has its own palette, framing, trail length and chaotic parameter band. `sonividens_attractor_test` checks every band for a positive Lyapunov exponent.

![Lorenz attractor preview](docs/previews/lorenz_attractor.jpg)

**Lorenz** (ember). Sparks fire on both crossings of `x = 0`, i.e. every switch between the wings.
```
dx/dt = σ(y - x)        σ = 10
dy/dt = x(ρ - z) - y    β = 8/3
dz/dt = xy - βz         ρ: 28 (quiet) → 36 (busy)
```

![Aizawa attractor preview](docs/previews/aizawa_attractor.jpg)

**Aizawa** (cyan). Points spiral around a sphere and climb a tube along its axis; sparks fire as they rise through the middle. Aizawa is fragile: every parameter has periodic windows close to the textbook values (`a = 0.94`, `e = 0.175`, ...). Only `e` is modulated, within [0.146, 0.169], which is chaotic at 0.001 resolution.
```
dx/dt = (z - b)x - dy                              a = 0.95, b = 0.7
dy/dt = dx + (z - b)y                              c = 0.6,  d = 3.5
dz/dt = c + az - z³/3 - (x² + y²)(1 + ez) + fzx³   f = 0.1,  e: 0.165 → 0.148
```

![Thomas attractor preview](docs/previews/thomas_attractor.jpg)

**Thomas** (green). The textbook `b ≈ 0.208` is only weakly chaotic and sits among periodic orbits, and from `b ≈ 0.105` upward the flow is almost entirely periodic. Small `b` gives robust "labyrinth chaos" instead: points wander a 3D lattice of channels. `b` stays in [0.045, 0.066], which is chaotic at 0.0005 resolution over 12,000 time units. Trails are long (400 time units) so that the channels show.
```
dx/dt = sin(y) - bx
dy/dt = sin(z) - by     b: 0.066 → 0.045
dz/dt = sin(x) - bz
```

![Dadras attractor preview](docs/previews/dadras_attractor.jpg)

**Dadras** (magenta). A two-scroll bow-tie; sparks fire whenever a point crosses between the scrolls. There is a periodic window at `c ≈ 1.830–1.842`; `c` stays in [1.86, 2.30]. Its dust crowds a dense core while the trails reach far out, which is why framing uses the 99th percentile of trail and dust distances rather than the dust alone.
```
dx/dt = y - ax + byz    a = 3, b = 2.7
dy/dt = cy - xz + z     d = 2, e = 9
dz/dt = dxy - ez        c: 1.90 → 2.30
```

### Live controls
All five attractors share one set of keyboard controls (`GeometryControls` in `render/geometry_controls.hpp`), which App passes down in `VisualUniforms::geometry`:

| Keys | Control | Range |
|------|---------|-------|
| `[` / `]` | moving points (leads) | 1 – 12, default 5 |
| `-` / `=` | trail length | ¼× – 2× the attractor's default, in √2 steps |
| `,` / `.` | flow speed, on top of the audio drive | ¼× – 4×, in √2 steps |
| `C` | palette | native, rainbow, fire, ice, aurora, mono |
| `T` | auto-rotation | on / off; mouse drag still works |
| `0` | reset | |

All twelve leads are always integrated, so a new point appears with its full trail. The trail ring holds the longest trail the controls allow; `sonividens_attractor_test` checks this for every attractor. The rainbow palette colours by the angle round the attractor's axis, so the colours stay attached to the shape as it turns: the two Lorenz wings get different colours, and the Aizawa sphere is wrapped in a colour wheel.

![Rainbow palette on Halvorsen, Lorenz, Aizawa and Dadras](docs/previews/attractor_rainbow.jpg)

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

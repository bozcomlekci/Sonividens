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

### Math visuals: fourier_epicycles, harmonograph, pendulum_fan
Three visuals built on classical mathematics rather than strange attractors. They share the attractors' renderer, backdrop and live controls. Each simulation is plain C++ (`render/epicycles.cpp`, `render/harmonograph.cpp`, `render/pendulum_fan.cpp`), and `render/math_visuals.cpp` maps the audio onto it and builds the geometry.

All three change figure on a **bass hit**. `visual_util::HitDetector` (`render/visual_util.hpp`) fires when the bass rises 0.25 above its recent troughs. On a test track this gave one hit per kick and none in the breakdown. A change happens on the first hit once the current figure has been on screen for 20 s, or after 60 s if no hit comes. The onset uniform is no use for this, because it sits near 1 throughout dense music.

`sonividens_math_visuals_test` checks the maths behind each visual (see below).

#### fourier_epicycles
A chain of rotating circles, each centred on the rim of the one before. The pen at the end of the chain draws the closed curve

```
z(θ) = Σ r_k · exp(i(n_k θ + φ_k))
```

Every frequency `n_k` is 1 mod m (1, 1 − m, 1 + m, 1 − 2m, ...), which gives the curve m-fold rotational symmetry.

![Fourier epicycles: a five-pointed star, then a seven-petal flower](docs/previews/fourier_epicycles.jpg)

- **The spectrum sizes the circles.** The circles share out the 32 spectrum bars, low bars to the big circles. The fundamental stays within ±10%, so the figure keeps its size, while each harmonic swings between 0.45× and 1.55× its base radius with its slice of the spectrum. The figure's points sharpen and its petals swell with the music.
- **Figures:** 3- to 8-fold, in three styles:
  - stars: phases 0, radii ∝ |n|^−1.3
  - polygons: alternating phases, radii ∝ |n|^−1.2
  - organic flowers: random phases, with radii chosen to loop the petals
- **Figure changes:** on a bass hit, the old circles shrink away while the new ones grow (at 2.5/s), so the pen never jumps.
- **Drawing:** the faint ghost of the whole closed curve, then:
  - the circles, coloured by spectrum band from red (sub-bass) to amber (highs)
  - the arms and the joints
  - the pen, with a trail of one turn (up to two with `=`)
- **Audio mapping:**
  - spectrum → circle radii
  - bass and onsets → rotation speed
  - bass hits → a new figure
  - beat → pen size and glow
- **Controls:** `[` / `]` change the number of circles four at a time (4 – 48, default 20), and `T` turns the figure slowly in its plane.
- **Tests:** the frequency families, m-fold symmetry for every style and m, the chain and its bounds, and continuity through a crossfade.

#### harmonograph
A 3D rotary harmonograph. The pen is the sum of two damped pendulums circling in opposite directions in the xy plane, one at frequency p and one at q, each with a small swing in z. Every axis of every pendulum is one oscillator:

```
x(t) = A_px(t) sin φ_px(t) + A_qx(t) sin φ_qx(t)        (likewise y, z)
dφ/dt = 2π f,   dA/dt = −d A
```

With p : q a small whole-number ratio the pen draws a (p + q)-pointed rosette. A slight detuning makes the rosette precess, and as the swings decay the curve spirals inward into nested loops.

![Harmonograph: a precessing pentagram, then the rosette of a new ratio](docs/previews/harmonograph.jpg)

- **Ratios:** 2 : 3, 3 : 2, 3 : 4, 1 : 3, 2 : 5, 3 : 5, 4 : 5 and 5 : 3. On a bass hit, the frequencies glide to another ratio, so the pen never jumps.
- **Audio mapping:**
  - loudness → how wide the pendulums swing: the bass pumps them up toward it, and without it they decay, so the figure spirals in
  - bass and onsets → speed
  - mids → detuning, i.e. how fast the rosette precesses
  - bass hits → a new ratio
  - beat → pen size and glow
- **Framing** uses the 90th percentile of the trail's radius, so faint outer loops left from a louder passage don't shrink the figure. The view is tilted about 25° off face-on and turns slowly around the rosette's axis (`T`).
- **Controls:** there is one pen, so `[` / `]` are ignored.
- **Tests:** the ratio sets, the frequency glide and detune, bounds, a pen that never jumps between samples, round circles, the drive, and evenly spaced trail samples.

#### pendulum_fan
A fan of double pendulums (two arms of length 1 and two bobs of mass 1, integrated with RK4 at 480 Hz), released at rest from almost the same position: each one's outer arm starts 10⁻⁴ rad further round than the one before. They swing as one ribbon at first, then chaos peels them apart, and within a few swings they are scattered.

![Pendulum fan: a ribbon soon after release, then chaos](docs/previews/pendulum_fan.jpg)

- **Audio mapping:**
  - loudness → the energy a thermostat eases the pendulums toward: quiet music gives gentle swings, loud music flips them over the top
  - bass hits → kicks along the current motion
  - bass → speed
  - a bass hit once they have scattered → they are gathered back onto one pendulum, trails included, and peel apart again
- **Shared brightness:** additive blending would stack coincident pendulums into a white blur, so pendulums drawn on top of each other share 2.5 pendulums' worth of brightness. Each brightens to full as it separates from its neighbours.
- **Colours** run across the fan over the same stretch of the hue wheel whatever the count.
- **Controls:** `[` / `]` change the number of pendulums four at a time (4 – 48, default 20). `T` is ignored, because gravity points down; dragging with the mouse still tilts the view.
- **Tests:** energy conservation without the thermostat, the two normal modes (ω² = (2 ∓ √2) g with θ₂ = ±√2 θ₁), chaos versus calm, the kick, the thermostat, and resync.

### Live controls
The attractors and the math visuals share one set of keyboard controls (`GeometryControls` in `render/geometry_controls.hpp`), which App passes down in `VisualUniforms::geometry`:

| Keys | Control | Range |
|------|---------|-------|
| `[` / `]` | moving points (leads) | 1 – 12, default 5. On the epicycles and the pendulum fan, four circles or pendulums per step (4 – 48); the harmonograph ignores them |
| `-` / `=` | trail length | ¼× – 2× the visual's default, in √2 steps |
| `,` / `.` | speed, on top of the audio drive | ¼× – 4×, in √2 steps |
| `C` | palette | native, rainbow, fire, ice, aurora, mono |
| `T` | auto-rotation | on / off; mouse drag still works. The epicycles turn in their plane; the pendulum fan ignores it |
| `0` | reset | |

All twelve attractor leads and all 48 pendulums are always integrated, so a new point or pendulum appears with its full trail; new epicycle circles grow in. Each trail ring holds the longest trail the controls allow, which `sonividens_attractor_test` checks for every attractor. The rainbow palette colours by the angle round the attractor's axis, so the colours stay attached to the shape as it turns: the two Lorenz wings get different colours, and the Aizawa sphere is wrapped in a colour wheel.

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

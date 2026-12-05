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

These visuals are not a single fullscreen fragment shader. They draw the shared `line_art_backdrop.frag`, and then `GeometryVisuals` (`render/geometry_visuals.cpp`) draws glowing lines and point sprites on top with `line_art.vert/.frag` and additive blending. The draw modes are trails, dust streaks, dust dots, heads, sparks, guide lines and seeds (filled discs lit like beads). The simulations are plain C++ with no GL or Win32, so they build and test on any platform.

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

### Math visuals: fourier_epicycles, harmonograph, pendulum_fan, chladni_plate, phyllotaxis
Five visuals built on classical mathematics and physics rather than strange attractors. They share the attractors' renderer, backdrop and live controls. Each simulation is plain C++ (`render/epicycles.cpp`, `render/harmonograph.cpp`, `render/pendulum_fan.cpp`, `render/chladni.cpp`, `render/phyllotaxis.cpp`), and `render/math_visuals.cpp` maps the audio onto it and builds the geometry.

All five change figure on a **bass hit**. `visual_util::HitDetector` (`render/visual_util.hpp`) fires when the bass rises 0.25 above its recent troughs. On a test track this gave one hit per kick and none in the breakdown. A change happens on the first hit once the current figure has been on screen for 20 s (10 s on the Chladni plate, whose sand settles in about two), or after 60 s if no hit comes. The onset uniform is no use for this, because it sits near 1 throughout dense music.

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

#### chladni_plate
Chladni figures: sand on a square plate that vibrates in one of its modes gathers along the nodal lines, where the plate stands still. The displacement of mode (n, m) is the classic free-edge approximation

```
Z(x, y) = cos(nπu) cos(mπv) + s cos(mπu) cos(nπv)        u = (x + 1)/2,  v = (y + 1)/2,  s = ±1
```

across the plate [−1, 1]². The symmetric pair of terms (s = +1) and the antisymmetric one (s = −1, which always has a nodal line on the diagonal) give different figures for the same n and m.

![Chladni plate: two of its figures in golden sand](docs/previews/chladni_plate.jpg)

- **Sand:** each grain hops at random in proportion to how far the plate moves under it, and drifts down the slope of Z² toward the nearest node, so the sand gathers on the lines. In each step of at most 1/120 s, a grain moves by

  ```
  Δ = −min(0.25 h, 0.5 / |∇Z|²) · Z ∇Z  +  shake · 0.35 √(3h) · (|Z|/2 + floor) · U(−1, 1)
  ```

  on each axis. The drift is capped at half the way to the node (|Z| / |∇Z|), so the sand never jumps across a line on the finest modes. A grain on a line still hops by the floor, which gives the lines their width.
- **Modes:** 33, from (3, 2) to (9, 7), ordered by frequency (n² + m²). Modes whose lines meet in a many-armed star are left out, because sand heaps up in the star instead of drawing lines.
- **Figure changes:** on a bass hit, the plate glides into a new mode over 1.5 s. The two displacements blend with a smoothstep, and the sand follows the lines as they move.
- **Audio mapping:**
  - spectral centroid (the brightness of the music, smoothed over a few seconds) → the next mode: a centroid of 0.15 picks the lowest, 0.50 the highest. The pick is jittered by up to three places and is never the current mode. On a test track the centroid ran from 0.15 to 0.63 (median 0.31).
  - loudness and beat → how hard the plate shakes (0.35 + 1.1 × loudness + 0.8 × beat)
  - highs and beat → the floor: the highs keep the lines shimmering, and a strong beat throws the sand off them for a moment
  - bass hits → a new figure
  - beat → grain size
- **Drawing:** the plate's rim, each grain's last hop as a faint streak, and the grain itself as a dot. Sand on a line is brighter than sand in flight, and each grain's colour follows how much the plate moves under it. More sand is drawn dimmer, by √(10,000 / grains), so the lines don't burn out.
- **Controls:** `[` / `]` change the sand 2,000 grains at a time (2,000 – 24,000, default 10,000), and `,` / `.` how fast it moves. There are no trails, so `-` / `=` are ignored. The figures are tied to the square edges, so `T` is ignored too; dragging with the mouse still tilts the plate.
- **Tests:**
  - the mode list: distinct modes, n ≠ m within the plate's orders, sorted by frequency
  - the displacement against the formula, and its gradient against finite differences
  - the swap symmetry, and the diagonal nodal line of the antisymmetric modes
  - the sand settling within 3 s on the lowest, middle and highest modes (its mean |Z|/2 falls tenfold) and staying on the plate
  - on a still plate, the drift never carrying a grain across a line
  - the glide: it starts from the old displacement, changes smoothly, ends on the new one, and the sand settles on the new lines
  - resizing the sand

#### phyllotaxis
A growing sunflower head. In Vogel's model, seed k sits at radius √k and angle k·α. With the golden angle α = 137.5°, the seeds pack evenly and line up in two families of spirals (parastichies) whose counts are neighbouring Fibonacci numbers. The other noble angles, 2π / (k + 1/φ) for k = 3, 4, 5, pack just as evenly with other spiral counts: k = 3 gives the Lucas numbers, e.g. 29 and 47.

![Phyllotaxis: the golden sunflower in a quiet passage, then twisted into arms in the drop, with a new arrangement growing from the centre](docs/previews/phyllotaxis.jpg)

- **Growth:** seeds are born at the centre, each turned by the divergence angle from the one before, and move outward as the square root of their age. Each keeps its birth angle. Newborns grow to full size over their first 12 births, and the oldest fade out at the rim. The head always holds more seeds than it shows, and the view eases to fit however many are shown.
- **Angle changes:** on a bass hit, the newborn seeds take another of the four noble angles. The seeds already born keep theirs, so the new arrangement grows outward from the centre.
- **Twist:** the mids turn every seed by an angle proportional to its age, up to 0.007 rad (about 0.4°) per birth. This detunes the divergence angle of the whole head at once, so the even packing winds into sweeping arms, and unwinds when the mids fall.
- **Colour:** seed by seed, by spiral. The spirals that show at mid radius (the spiral count nearest 2.2 √(n/2) for n seeds) are ranked round the head. Neighbouring spirals get neighbouring hues, up one side of the head and back down the other, so there is no seam.
- **Audio mapping:**
  - bass → growth: 6 seeds a second at rest, up to 36 with full bass (rising quickly, easing off slowly)
  - mids → the twist, and how fast the head spins
  - spectrum → each seed's size and glow, by its radius: the bass lights the core, the highs the rim
  - bass hits → a new divergence angle for the newborns
  - beat → seed size
- **Drawing:** each seed is a filled disc lit from the upper left like a bead (the line-art pass's seed mode), sized to the spacing between seeds, so the head looks packed.
- **Controls:** `[` / `]` change the number of seeds 250 at a time (250 – 3,000, default 1,250), `,` / `.` how fast the head grows, and `T` stops its slow spin. There are no trails, so `-` / `=` are ignored.
- **Tests:**
  - the four noble angles
  - the spiral counts: Fibonacci for the golden angle, Lucas for the next
  - the packing: for every angle, a seed's nearest neighbour lies along one of its family's spirals, and the seeds are as far apart at the centre as at the rim (within 12%)
  - the spiral ranks: seeds a spiral count apart share a spiral, and neighbouring spirals get neighbouring ranks
  - growth: smooth, and a new angle never moves the seeds already born
  - the twist: the same as detuning the angle
  - a long gap: one huge step leaves the seeds where many small ones would

### Field visual: reaction_diffusion
Gray–Scott reaction–diffusion: two chemicals, A and B, spread across a 256×144 grid. B feeds on A (A + 2B → 3B), fresh A is fed in at rate f, and B is removed at rate f + k. One iteration of Karl Sims' discrete form is

```
A += Da ∇²A − A B² + f (1 − A)        Da = 1
B += Db ∇²B + A B² − (f + k) B        Db = 0.5
```

with a 3×3 Laplacian (centre −1, sides 0.2, corners 0.05) and closed edges. Depending on f and k, B settles into spots, worms or coral. The simulation runs on the CPU (`render/reaction_diffusion.cpp`), and `render/field_visuals.cpp` uploads B as a one-channel texture every frame. It is the first visual on this texture path.

![Reaction-diffusion: coral in a drop, then worms breaking into spots when the music thins out](docs/previews/reaction_diffusion.jpg)

- **Flow:** every frame the pattern is zoomed out slightly from the centre and turned (semi-Lagrangian, bilinear), so it keeps growing outward and never freezes into a still image. The swirl reverses now and then.
- **Regimes:** the loudness, smoothed over a few seconds, sweeps the rates along `regime_rates(s)`, which runs from spots (s = 0, f = 0.030) through worms (s = 0.65) to coral (s = 1, f = 0.0545). The pattern needs seconds to reshape, so a drop visibly grows into coral and a breakdown breaks it back into worms and spots.
- **Audio mapping:**
  - loudness (slow) → the regime
  - bass → growth speed and the outward flow
  - mids → how fast the swirl turns
  - bass hits → a seed of new growth (at most one every 0.3 s); the first hit once 20 s have passed (or 60 s without hits) also reverses the swirl and scatters eight seeds
  - beat → rim glow and a slight push in
  - highs → highlights on the crests
- **Shading** (`reaction_diffusion.frag`): the texture is smoothed with a cubic B-spline (four bilinear taps), so the relief has no facets at the cell size. B is the height: its gradient gives a normal for diffuse and specular light from the upper left, so the worms read as glossy tubes. Ridges take the palette colour, the rims where they meet the valleys take its complement (gold on the native teal), and the valleys stay near-black with a halo that swells with the bass. With the background off, the valleys become the colour key, so only the pattern floats on the desktop.
- **Start-up:** the pattern grows in from 40 seeds. Until it has had 1,600 iterations, each frame spends the rest of a 5 ms budget on extra ones, so it fills the screen within about a second without stalling a frame.
- **Controls:** `,` / `.` speed up or slow down the growth and the flow, `C` changes the palette and `T` stops the swirl. It has no points or trails, so `[ ]` and `- =` are ignored.
- **Tests** (`sonividens_pattern_visuals_test`): one iteration changes the total of A + B by exactly the feed minus the removal (so diffusion conserves it and the edges are closed), tiny B is flushed to zero, zoom and turn move the pattern outward and counter-clockwise, every corner of the clamp band stays bounded, the whole regime path stays alive, and spots and coral differ as they should (many small blobs against one labyrinth).

### Field visual: spectrum_ridgeline
The last few seconds of the spectrum as stacked ridgelines, like a mountain range seen from above the front ridge. Each ridge is one moment's spectrum. The newest rises in at the front, and the stack scrolls back and shrinks in mild perspective. Every ridge has a dark body that hides the ridges behind it.

![Spectrum ridgeline: a drop in the native palette, then the second drop arriving in the rainbow palette](docs/previews/spectrum_ridgeline.jpg)

- **History** (`render/spectrum_history.cpp`, portable): `SpectrumHistory` keeps 128 rows of 256 byte heights in a ring, and the texture is that ring. A new ridge rewrites one texture row (`FieldTexture::upload_row`), and the shader finds the newest through `u_head`.
- **Ridge shape:** the 32 bands are mirrored about the middle, so the bass forms the central peak and the highs fall away to both sides. They span the central 72% of the row; the margins stay flat. The low bands get more of the width (bin = r^1.3 × 31). A Catmull-Rom spline joins the bands, clamped between each pair it joins: unclamped, it overshoots beside a plateau and puts a notch in the middle of a bass peak. Heights are raised to the power 0.55, which lifts quiet bands, and the envelope 1 − r² brings the ridge down to the flat margins.
- **Peaks:** smooth noise (a knot every four columns, eased between) multiplies the ridge, cutting 30% to 80% into it, so it breaks into jagged peaks; a faint 0.8% of noise is added on top, so the flat margins still read as lines.
- **Audio mapping:**
  - spectrum, lightly smoothed (rising quickly, falling more slowly) → each new ridge
  - highs → how deeply the noise cuts into the ridges, so bright music gives jagged peaks
  - beat → the front ridges swell (up to 30%) and flash
  - bass → a faint glow on the horizon
- **Scrolling:** ridges arrive 24 a second at 1× speed, and the stack moves smoothly between arrivals (`u_phase`). When a frame brings several (at high speed), their spectra are spread between the last frame's and this one's, so fast scrolling stays smooth.
- **Shading** (`spectrum_ridgeline.frag`): each pixel walks the ridges front to back, adding each ridge's line and then its opaque body, and stops once nothing behind can show through. It starts at the first ridge whose crest can reach the pixel, found in closed form, so it does not walk the rows that cannot. Lines are antialiased across their slope, back rows are dimmer and narrower, and a soft glow spills above each line. The rainbow palette colours by frequency: red bass in the middle, violet highs at the sides. With the background off, the bodies become the colour key, so the lines float on the desktop and still hide the ones behind them.
- **Start-up:** a new history is flat but for faint noise, so the visual opens on a full stack of near-flat lines that the music then raises.
- **Controls:** `-` / `=` set the number of lines (16 – 128, default 64), `,` / `.` how fast they scroll back, and `C` the palette. `[ ]` and `T` are ignored.
- **Tests** (`sonividens_pattern_visuals_test`): the ring's order, a flat new history, the ridge's shape (mirrored, the bass peaking in the middle and smooth across it, a high band where its bin sits, the compressed level under the envelope, flat margins, more width for the low bins), and noise that stays within its cut and cuts deeper as the jitter rises.

### Live controls
The attractors, the math visuals and the field visuals share one set of keyboard controls (`GeometryControls` in `render/geometry_controls.hpp`), which App passes down in `VisualUniforms::geometry`. `control_use()` in `render/live_controls.cpp` lists the keys each visual uses:

| Keys | Control | Range |
|------|---------|-------|
| `[` / `]` | moving points (leads) | 1 – 12, default 5. On the epicycles and the pendulum fan, four circles or pendulums per step (4 – 48); on the Chladni plate, 2,000 grains of sand per step (2,000 – 24,000); on the phyllotaxis, 250 seeds per step (250 – 3,000); the harmonograph and the field visuals ignore them |
| `-` / `=` | trail length | ¼× – 2× the visual's default, in √2 steps. On `spectrum_ridgeline`, the number of lines (16 – 128, default 64); the Chladni plate, the phyllotaxis and `reaction_diffusion` ignore them |
| `,` / `.` | speed, on top of the audio drive | ¼× – 4×, in √2 steps. On the Chladni plate, how fast the sand moves; on the phyllotaxis, how fast the head grows; on `reaction_diffusion`, how fast the pattern grows and flows; on `spectrum_ridgeline`, how fast the ridges scroll back |
| `C` | palette | native, rainbow, fire, ice, aurora, mono |
| `T` | auto-rotation | on / off; mouse drag still works. The epicycles turn in their plane and the phyllotaxis spins; the pendulum fan, the Chladni plate and `spectrum_ridgeline` ignore it; `reaction_diffusion` stops its swirl |
| `0` | reset | |

All twelve attractor leads and all 48 pendulums are always integrated, so a new point or pendulum appears with its full trail; new epicycle circles grow in. New grains of sand land at random and settle within a few seconds, and the phyllotaxis head always holds more seeds than it shows, so more seeds widen the view onto older ones at the rim. Each trail ring holds the longest trail the controls allow, which `sonividens_attractor_test` checks for every attractor. The rainbow palette colours by the angle round the attractor's axis, so the colours stay attached to the shape as it turns: the two Lorenz wings get different colours, and the Aizawa sphere is wrapped in a colour wheel.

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

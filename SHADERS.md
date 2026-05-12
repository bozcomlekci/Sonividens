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

#version 330 core
// Gray-Scott reaction-diffusion, shaded as a lit relief. The CPU steps the
// simulation (render/reaction_diffusion.cpp) and uploads chemical B as a
// one-channel texture (render/field_visuals.cpp). This shader smooths it
// with a cubic B-spline, lights it as a height field and colours it from
// the selected palette: ridges in the palette colour, rims in its
// complement that flash on the beat, highlights that sparkle with the highs.
out vec4 fragColor;

uniform vec2  u_resolution;
uniform float u_time;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_highEnergy;
uniform float u_vignette;
uniform float u_showBackground;

uniform sampler2D u_field;          // chemical B, 0..1, on texture unit 0
uniform vec2      u_fieldSize;      // in cells
uniform float     u_paletteHue;
uniform float     u_paletteSat;
uniform float     u_paletteRainbow;

vec3 hsv(float h, float s, float v) {
    vec3 k = clamp(abs(fract(h + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    return v * mix(vec3(1.0), k, s);
}

// The field at `cell` (in cells, cell k spanning k..k+1), smoothed with a
// cubic B-spline from four bilinear taps, so the relief has no facets at
// the cell size.
float field(vec2 cell) {
    vec2 p  = cell - 0.5;
    vec2 i  = floor(p);
    vec2 f  = p - i;
    vec2 f2 = f * f;
    vec2 f3 = f2 * f;
    vec2 w0 = (1.0 - 3.0 * f + 3.0 * f2 - f3) / 6.0;
    vec2 w1 = (4.0 - 6.0 * f2 + 3.0 * f3) / 6.0;
    vec2 w3 = f3 / 6.0;
    vec2 g0 = w0 + w1;          // the weights sum to 1, so g1 = 1 - g0
    vec2 g1 = 1.0 - g0;
    vec2 inv = 1.0 / u_fieldSize;
    vec2 t0 = (i - 0.5 + w1 / g0) * inv;
    vec2 t1 = (i + 1.5 + w3 / max(g1, 1e-5)) * inv;
    float a = texture(u_field, vec2(t0.x, t0.y)).r;
    float b = texture(u_field, vec2(t1.x, t0.y)).r;
    float c = texture(u_field, vec2(t0.x, t1.y)).r;
    float d = texture(u_field, vec2(t1.x, t1.y)).r;
    return mix(mix(a, b, g1.x), mix(c, d, g1.x), g1.y);
}

void main() {
    // Cover the screen with the field, keeping the cells square; a light
    // push in on every beat.
    float scale = max(u_resolution.x / u_fieldSize.x, u_resolution.y / u_fieldSize.y);
    vec2  rel   = (gl_FragCoord.xy - 0.5 * u_resolution) / (scale * (1.0 + 0.015 * u_beatPulse));
    vec2  cell  = rel + 0.5 * u_fieldSize;

    // The field itself is the height, so the crests stay rounded; the
    // colour follows a sharper mask.
    const float e = 0.6;  // cells
    float v  = field(cell);
    float gx = (field(cell + vec2(e, 0.0)) - field(cell - vec2(e, 0.0))) / (2.0 * e);
    float gy = (field(cell + vec2(0.0, e)) - field(cell - vec2(0.0, e))) / (2.0 * e);
    float h  = smoothstep(0.12, 0.45, v);

    if (u_showBackground < 0.5 && h < 0.35) {
        // Colour key: the layered window turns this transparent, so only
        // the pattern floats over the desktop.
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }

    // Light from the upper left, seen from straight above.
    vec3  n    = normalize(vec3(-3.0 * gx, -3.0 * gy, 1.0));
    vec3  l    = normalize(vec3(-0.45, 0.55, 0.70));
    float diff = max(dot(n, l), 0.0);
    float spec = pow(max(dot(n, normalize(l + vec3(0.0, 0.0, 1.0))), 0.0), 36.0);

    vec2  uv  = (gl_FragCoord.xy - 0.5 * u_resolution) / min(u_resolution.x, u_resolution.y);
    float hue = u_paletteHue;
    if (u_paletteRainbow > 0.5) hue = atan(uv.y, uv.x) / 6.2831853 + 0.02 * u_time;
    vec3 ridge  = hsv(hue, 0.72 * u_paletteSat, 1.0);
    vec3 rim    = hsv(hue + 0.60, 0.80 * u_paletteSat, 1.0);
    vec3 valley = hsv(hue + 0.04, 0.70 * u_paletteSat, 0.030);

    // Valleys: near-black, with a faint halo that swells with the bass.
    float r    = length(uv);
    float glow = exp(-r * r * (4.0 - 1.5 * u_bassEnergy)) * (0.5 + 0.5 * u_bassEnergy);
    vec3  col  = valley * (0.6 + 1.6 * glow);

    // Ridges: lit relief in the palette colour.
    col = mix(col, ridge * (0.16 + 0.84 * diff), h);
    // Rims, where the ridges meet the valleys: glow brighter on the beat.
    float edge = 4.0 * h * (1.0 - h);
    col += rim * edge * edge * (0.12 + 0.50 * u_beatPulse + 0.15 * u_bassEnergy);
    // Highlights on the crests.
    col += vec3(1.0, 0.97, 0.92) * spec * h * (0.25 + 0.85 * u_highEnergy);

    // Faint drifting grain keeps the dark areas from banding.
    float grain = fract(sin(dot(gl_FragCoord.xy + floor(u_time * 24.0), vec2(12.9898, 78.233))) * 43758.5453);
    col += (grain - 0.5) * 0.006;

    float vig = smoothstep(1.35, 0.30, r * (1.0 + u_vignette));
    col *= u_showBackground < 0.5 ? 1.0 : vig;
    fragColor = vec4(max(col, 0.0), 1.0);
}

#version 330 core
// The spectrum's recent history as stacked ridgelines. The CPU keeps one
// ridge per moment in a ring of texture rows (render/spectrum_history.cpp).
// This shader stacks them with the newest at the front, receding with mild
// perspective, and walks them front to back: each ridge's line, then its
// dark body, which hides the ridges behind it.
out vec4 fragColor;

uniform vec2  u_resolution;
uniform float u_time;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_vignette;
uniform float u_showBackground;

uniform sampler2D u_field;           // ridge heights, one ring row per moment (unit 0)
uniform vec2      u_fieldSize;       // columns, ring rows
uniform float     u_head;            // ring row of the newest ridge
uniform float     u_lines;           // ridges shown
uniform float     u_phase;           // 0..1: how far the stack has moved since the newest ridge arrived
uniform float     u_ridgeWidth;      // share of a row the ridge spans; the rest is flat margin
uniform float     u_paletteHue;
uniform float     u_paletteSat;
uniform float     u_paletteRainbow;

// Perspective: the back row is drawn 1 / (1 + kTilt) the size of the front.
const float kTilt   = 1.1;
// The front and back baselines, in screen heights from the bottom. The
// front sits just below the screen, so new ridges rise into view.
const float kFrontY = -0.03;
const float kBackY  = 0.80;
// The front ridge's full height, in screen heights, and how much the beat
// swells the front ridges.
const float kHeight = 0.38;
const float kSwell  = 0.30;

vec3 hsv(float h, float s, float v) {
    vec3 k = clamp(abs(fract(h + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0) - 1.0, 0.0, 1.0);
    return v * mix(vec3(1.0), k, s);
}

// A row's size at `depth` (0 front, 1 back), and its baseline for size s.
float sizeAt(float depth) { return 1.0 / (1.0 + kTilt * depth); }
float baselineAt(float s) { return kFrontY + (kBackY - kFrontY) * (1.0 - s) / (1.0 - sizeAt(1.0)); }

// Height (0..1) of the ridge `age` rows old at x (0..1 across its row).
float ridge(float age, float x) {
    float slot = mod(u_head - age, u_fieldSize.y);
    return texture(u_field, vec2(x, (slot + 0.5) / u_fieldSize.y)).r;
}

void main() {
    float px     = 1.0 / u_resolution.y;                          // one pixel, in screen heights
    float y      = gl_FragCoord.y * px;                            // 0 at the bottom
    float x      = (gl_FragCoord.x - 0.5 * u_resolution.x) * px;  // 0 in the middle
    float halfW  = 0.92 * min(0.5 * u_resolution.x * px, 0.80);   // the front row's half width
    bool  keyed  = u_showBackground < 0.5;

    // Near-black, with a faint glow on the horizon that swells with the bass.
    vec3 tint = hsv(u_paletteHue, 0.6 * u_paletteSat, 1.0);
    vec3 bg   = vec3(0.004, 0.005, 0.010) + tint * 0.05 * smoothstep(0.30, 1.0, y) * (0.5 + 0.5 * u_bassEnergy);
    if (keyed) bg = vec3(0.0);

    // Rows in front of `first` cannot reach this pixel: a row's crest lies
    // at most kHeight (1 + kSwell) s above its baseline, and that reach
    // rises steadily from front to back.
    float slope0 = (kBackY - kFrontY) / (1.0 - sizeAt(1.0));
    float sMax   = (kFrontY + slope0 - y) / (slope0 - kHeight * (1.0 + kSwell));
    float first  = sMax >= 1.0 ? 0.0 : floor((1.0 / max(sMax, 1e-3) - 1.0) / kTilt * u_lines - u_phase);

    vec3  col = vec3(0.0);  // front to back, premultiplied
    float T   = 1.0;        // how much still shows through
    float dx  = 1.0 / u_fieldSize.x;
    int   n   = int(u_lines);
    for (int i = max(int(first), 0); i < n && i < 160; ++i) {
        float age   = float(i);
        float depth = (age + u_phase) / u_lines;
        float s     = sizeAt(depth);
        float half_ = halfW * (0.62 + 0.38 * s);  // back rows are narrower
        float tx    = 0.5 + x / (2.0 * half_);
        float ends  = clamp(min(tx, 1.0 - tx) * 2.0 * half_ / px + 0.5, 0.0, 1.0);  // soft row ends
        if (ends <= 0.0) continue;

        float H     = kHeight * s * (1.0 + kSwell * u_beatPulse * exp(-10.0 * depth));
        float h     = ridge(age, tx);
        float slope = (ridge(age, tx + dx) - ridge(age, tx - dx)) / (2.0 * dx) * H / (2.0 * half_);
        // Distance above the line, in pixels, measured across it.
        float above = (y - baselineAt(s) - H * h) / px / sqrt(1.0 + slope * slope);

        // Rows fade in at the front and out at the back.
        float fade  = smoothstep(0.0, 1.5 / u_lines, depth) * smoothstep(1.0, 0.86, depth) * ends;
        float w     = 0.65 + 0.55 * s;  // half the line's width, in pixels
        float lineA = (1.0 - smoothstep(w - 0.6, w + 0.6, abs(above))) * fade;
        float bodyA = smoothstep(0.6, -0.6, above) * fade;

        // Crests are brighter and more colourful; the beat flashes the front.
        float bright = (0.55 + 0.95 * h) * mix(1.0, 0.40, depth) * (1.0 + 1.2 * u_beatPulse * exp(-12.0 * depth));
        float hue    = u_paletteRainbow > 0.5 ? 0.78 * clamp(abs(tx - 0.5) * 2.0 / u_ridgeWidth, 0.0, 1.0)
                                              : u_paletteHue;
        vec3  line   = hsv(hue, u_paletteSat * (0.25 + 0.65 * h), 1.0) * bright;
        // A soft glow above each line spills over the ridges behind it
        // (not with the background off: it would show as a dark smudge).
        float glow   = above > 0.0 && !keyed ? 0.22 * exp(-above / (1.5 + 5.0 * s)) * fade : 0.0;

        float a = max(lineA, bodyA);
        col += T * (line * lineA + bg * max(bodyA - lineA, 0.0) + line * glow * (1.0 - a));
        T *= 1.0 - a;
        if (T < 0.004) break;
    }
    col += T * bg;

    if (keyed) {
        // Colour key: the layered window turns this transparent, so only
        // the lines float over the desktop, still hiding the ones behind.
        fragColor = max(col.r, max(col.g, col.b)) < 0.05 ? vec4(1.0, 0.0, 1.0, 1.0) : vec4(col, 1.0);
        return;
    }

    // Faint drifting grain keeps the dark areas from banding.
    float grain = fract(sin(dot(gl_FragCoord.xy + floor(u_time * 24.0), vec2(12.9898, 78.233))) * 43758.5453);
    col += (grain - 0.5) * 0.005;
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution) * px;
    col *= smoothstep(1.45, 0.35, length(uv) * (1.0 + u_vignette));
    fragColor = vec4(max(col, 0.0), 1.0);
}

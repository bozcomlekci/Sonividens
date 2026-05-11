#version 330 core
out vec4 fragColor;

uniform vec2  u_resolution;
uniform float u_time;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_midEnergy;
uniform float u_highEnergy;
uniform float u_onsetStrength;
uniform float u_pixelSize;
uniform float u_warpAmount;
uniform float u_bloomAmount;
uniform float u_hueShift;
uniform float u_vignette;
uniform float u_showBackground;

// 32 log-frequency spectrum bars from ~30 Hz to ~16 kHz, supplied by LiveAnalyzer.
uniform float u_spectrum[32];
const int BARS = 32;

const float TAU = 6.28318530718;

vec3 hueRotate(vec3 c, float h) {
    const mat3 yiq = mat3(0.299, 0.587, 0.114,
                          0.596, -0.274, -0.322,
                          0.211, -0.523, 0.312);
    const mat3 rgb = mat3(1.0, 0.956, 0.621,
                          1.0, -0.272, -0.647,
                          1.0, -1.106, 1.703);
    vec3 yiqv = c * yiq;
    float s = sin(h), co = cos(h);
    
    // Explicitly update y and z to avoid swizzle-assignment driver issues.
    vec2 rotated = mat2(co, -s, s, co) * vec2(yiqv.y, yiqv.z);
    yiqv.y = rotated.x;
    yiqv.z = rotated.y;
    
    return yiqv * rgb;
}

void main() {
    vec2 uv = gl_FragCoord.xy / u_resolution;

    int idx = int(floor(uv.x * float(BARS)));
    idx = clamp(idx, 0, BARS - 1);
    float local = fract(uv.x * float(BARS));

    float v = u_spectrum[idx];

    // Inner gap between bars (sharper for thinner bars).
    float gap = smoothstep(0.02, 0.06, local) * smoothstep(0.02, 0.06, 1.0 - local);

    // Bar height with a "peak hold" overshoot driven by onset.
    float h = clamp(v * (1.0 + 0.35 * u_onsetStrength), 0.0, 1.0);
    float bar = smoothstep(h + 0.003, h - 0.003, uv.y);

    // Per-bar hue (cool->warm from low to high frequencies).
    float hue = (float(idx) / float(BARS - 1)) * 0.85 + u_hueShift;
    vec3 base = hueRotate(vec3(1.0, 0.30, 0.45), hue * TAU);

    // Body brightness with vertical falloff.
    vec3 col = base * bar * gap * (0.55 + 0.95 * h);

    // Glow above the tip — bloom drives this.
    float aboveTip = smoothstep(h, h + 0.05, uv.y);
    float belowEdge = smoothstep(h + 0.10, h + 0.02, uv.y);
    float tipGlow = aboveTip * belowEdge * gap * (0.6 + 1.5 * u_bloomAmount) * h;
    col += base * tipGlow;

    // Reflection beneath bars on the bottom 18%.
    float refMask = 0.0;
    if (uv.y < 0.18) {
        float refY = 0.18 - uv.y;
        float refBar = smoothstep(h + 0.003, h - 0.003, refY / 0.36);
        refMask = refBar * gap * 0.20 * (1.0 - uv.y * 5.5);
        col += base * refMask;
    }

    // Beat-driven background wash. Skipped in bg-off mode so the wash itself
    // doesn't keep every pixel just-above-zero (which would defeat the colour
    // key match below).
    if (u_showBackground >= 0.5) {
        col += vec3(0.05, 0.07, 0.13) * (0.7 + 0.6 * u_beatPulse);
    }

    // Horizontal scanlines for retro feel.
    col *= 0.93 + 0.07 * sin(uv.y * u_resolution.y * 1.4);

    // Vignette.
    vec2 circ = uv - 0.5;
    col *= mix(1.0, 1.0 - u_vignette, smoothstep(0.3, 0.95, length(circ)));

    if (u_showBackground < 0.5) {
        // Foreground = bar body, tip glow, or reflection. Any pixel not
        // covered by those becomes the magenta colour key (-> transparent).
        float fg = max(max(bar * gap, tipGlow), refMask);
        if (fg < 0.02) {
            fragColor = vec4(1.0, 0.0, 1.0, 1.0);
            return;
        }
    }

    fragColor = vec4(col, 1.0);
}

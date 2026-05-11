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

const float TAU = 6.28318530718;

float hash(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

float snoise2(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i),               hash(i + vec2(1.0, 0.0)), f.x),
               mix(hash(i + vec2(0.0, 1.0)),  hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

vec3 palette(float t) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);
    vec3 d = vec3(0.00, 0.33, 0.67);
    return a + b * cos(TAU * (c * t + d));
}

void main() {
    // Correct aspect ratio handling
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution) / max(min(u_resolution.x, u_resolution.y), 1.0);
    // Aggressive scale -- pushes the pattern frequency way up inside each
    // kaleidoscope petal.
    uv *= 3.0;

    // SMOOTH TRANSITION FIX: 
    // Instead of using 'floor(6.0 * u_midEnergy)' which causes jumps,
    // we use a continuous float symmetry. To avoid a visible "seam" where the 
    // circle doesn't close perfectly, we use a fixed symmetry count of 8 
    // but vary the INTENSITY of the fold and the drift of the pattern.
    
    float r = length(uv);
    float a = atan(uv.y, uv.x);
    
    // Fixed slices to ensure no popping seams, but we rotate the slices
    // slowly to give it a more organic kaleidoscope feel.
    float slices = 8.0;
    float slice_angle = TAU / slices;
    
    // Rotate coordinate system based on energy to make it feel reactive
    a += u_time * 0.1 + u_midEnergy * 0.5;
    
    a = mod(a, slice_angle);
    a = abs(a - slice_angle * 0.5);
    
    vec2 p = vec2(cos(a), sin(a)) * r;

    // Domain warp: pumps with bass.
    // Increased smoothing by using u_time drift for the noise coordinates.
    float warp = 0.15 + 1.20 * u_bassEnergy;
    vec2 noise_p = p * 2.6;
    p += warp * vec2(snoise2(noise_p + u_time * 0.3),
                     snoise2(noise_p - u_time * 0.25)) - warp * 0.5;

    // Many concentric rings + dense cross-hatching inside each petal.
    float t = u_time * (0.3 + 1.2 * u_highEnergy);
    float band = sin(40.0 * length(p) - t * 1.8)
               + 0.75 * sin(32.0 * p.x + t * 1.4)
               + 0.75 * sin(32.0 * p.y - t * 1.2)
               + 0.55 * sin(60.0 * length(p) + t * 2.1)
               + 0.45 * sin(24.0 * (p.x + p.y) - t * 1.5);
    float v = 0.5 + 0.18 * band;

    vec3 col = palette(v + u_hueShift + 0.15 * u_onsetStrength);

    // Beat flash and bloom - smoothed with a power curve
    float flash = (0.05 + 0.45 * u_beatPulse);
    col += vec3(1.0, 0.92, 0.75) * flash * pow(max(v, 0.0), 3.0) * (0.4 + u_bloomAmount);

    // Center bright core - reacts to beat
    col += vec3(1.0, 0.95, 0.9) * exp(-15.0 * r) * (0.4 + 0.8 * u_beatPulse);

    // Vignette.
    col *= mix(1.0, 1.0 - u_vignette, smoothstep(0.35, 1.2, r));

    fragColor = vec4(col, 1.0);
}

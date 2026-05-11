#version 330 core
out vec4 fragColor;

uniform vec2 u_resolution;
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

// --- noise primitives --------------------------------------------------------

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453123);
}

float noise(vec2 p) {
    vec2 i = floor(p);
    vec2 f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i + vec2(0.0, 0.0)), hash(i + vec2(1.0, 0.0)), f.x),
               mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}

vec3 palette(float t) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);
    vec3 d = vec3(0.00, 0.33, 0.67);
    return a + b * cos(6.28318 * (c * t + d));
}

void main() {
    // Correct aspect ratio calculation: centered coordinates [-1, 1] on the shorter axis
    vec2 p = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / min(u_resolution.x, u_resolution.y);

    // Smaller tiles than the previous chunky look so we can fit MORE distinct
    // patches across the canvas, paired with a higher noise frequency that
    // produces lots of independent colour patches.
    float targetPx = max(4.0, u_pixelSize * 1.4 * (1.0 + 2.0 * u_bassEnergy));
    float px = targetPx / min(u_resolution.x, u_resolution.y);
    vec2 grid_p = floor(p / px) * px;

    // High noise frequency = many independent patches visible at once.
    float n = noise(grid_p * 9.0 + u_time * 0.18);
    float h = n + u_hueShift + u_midEnergy * 0.5;
    
    vec3 color = palette(h);
    
    // Add pulsing intensity
    color *= 0.5 + 1.0 * u_beatPulse;
    
    // Add sharp highlights on onsets
    color += vec3(0.8, 0.9, 1.0) * step(0.9, n) * u_onsetStrength;

    // Standard vignette
    vec2 uv = gl_FragCoord.xy / u_resolution.xy;
    float dist = length(uv - 0.5);
    color *= mix(1.0, 1.0 - u_vignette, smoothstep(0.1, 0.65, dist));

    fragColor = vec4(color, 1.0);
}

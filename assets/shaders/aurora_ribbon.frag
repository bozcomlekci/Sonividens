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

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

void main() {
    // Aspect correction: Use min(x,y) to ensure the scene scales uniformly
    vec2 uv = gl_FragCoord.xy / u_resolution.xy;
    vec2 p = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / min(u_resolution.x, u_resolution.y);
    // Aggressive scale so trig terms below see many cycles even in a small
    // borderless window.
    p *= 3.5;

    float drift = sin(p.y * 10.0 + u_time * 0.7) * (0.05 + u_warpAmount);
    p.x += drift;

    // Stack of high-frequency ribbons crossing the canvas at multiple angles.
    float ribbonA = sin(p.x * 14.0 + u_time * 1.4 + p.y *  7.0);
    float ribbonB = sin(p.x * 22.0 - u_time * 1.1 - p.y * 12.0);
    float ribbonC = sin(p.x *  9.0 + u_time * 0.9 - p.y *  4.5);
    float ribbonD = sin(p.x * 32.0 + u_time * 0.6 + p.y * 18.0);
    float mixv = 0.5 + 0.5 * sin(u_time * 0.3 + u_hueShift * 6.2831);

    vec3 colA = vec3(0.10, 0.38, 0.54);
    vec3 colB = vec3(0.18, 0.72, 0.58);
    vec3 colC = vec3(0.96, 0.66, 0.26);
    vec3 base = mix(colA, colB, mixv);
    vec3 glow = mix(base, colC, clamp(u_highEnergy + u_onsetStrength * 0.4, 0.0, 1.0));

    float ribbons = smoothstep(0.15, 0.95,
                                0.5 + 0.18 * ribbonA + 0.18 * ribbonB
                                    + 0.14 * ribbonC + 0.12 * ribbonD);
    float grain = (hash(floor(gl_FragCoord.xy / 2.0)) - 0.5) * 0.03;
    vec3 color = base * (0.20 + ribbons * 0.55) + glow * ribbons * (0.25 + u_bloomAmount * 0.35);
    color += grain;
    color += vec3(0.10, 0.07, 0.03) * u_beatPulse;

    float vignette = smoothstep(1.35, 0.15, length(p));
    color *= mix(1.0 - u_vignette, 1.0, vignette);

    fragColor = vec4(color, 1.0);
}

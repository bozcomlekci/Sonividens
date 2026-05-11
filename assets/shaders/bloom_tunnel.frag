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

mat2 rot(float a) {
    float s = sin(a);
    float c = cos(a);
    return mat2(c, -s, s, c);
}

void main() {
    vec2 uv = gl_FragCoord.xy / u_resolution.xy;
    // Normalized centered coordinates with aspect correction
    vec2 p = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / min(u_resolution.x, u_resolution.y);

    p *= rot(0.18 * sin(u_time * 0.4));
    float radius = max(length(p), 0.001);
    float angle = atan(p.y, p.x);
    float tunnel = sin(14.0 / radius - u_time * (2.6 + u_bassEnergy * 2.4) + angle * 3.0);
    float spokes = cos(angle * 10.0 + u_time * 0.8);
    float pulse = 0.5 + 0.5 * tunnel;

    vec3 deep = vec3(0.06, 0.07, 0.15);
    vec3 cyan = vec3(0.18, 0.62, 0.74);
    vec3 amber = vec3(1.00, 0.62, 0.28);
    vec3 mag = vec3(0.62, 0.36, 0.82);

    vec3 color = mix(deep, cyan, pulse);
    color = mix(color, amber, clamp(u_beatPulse * 0.65 + u_onsetStrength * 0.25, 0.0, 1.0));
    color += mag * pow(max(spokes, 0.0), 8.0) * (0.15 + u_highEnergy * 0.35);
    color += amber * pow(pulse, 6.0) * (0.18 + u_bloomAmount * 0.55);

    float edge = smoothstep(0.75, 0.12, radius);
    color *= mix(1.0 - u_vignette, 1.0, edge);

    fragColor = vec4(color, 1.0);
}

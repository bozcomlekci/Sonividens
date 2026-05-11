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

vec3 palette(float t) {
    vec3 a = vec3(0.5);
    vec3 b = vec3(0.5);
    vec3 c = vec3(1.0);
    vec3 d = vec3(0.10, 0.43, 0.78);
    return a + b * cos(TAU * (c * t + d));
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution) / u_resolution.y;
    // Aggressive scale -- pushes the trig args below into many cycles.
    uv *= 3.5;

    float t = u_time;
    float bass = u_bassEnergy;
    float mid  = u_midEnergy;
    float high = u_highEnergy;

    // Dense seven-sine plasma; even with no audio you see a busy interference
    // field, with energy bands cranking the frequencies higher.
    float f1 = sin(uv.x * (18.0 + 14.0 * bass) + t * 0.9);
    float f2 = sin(uv.y * (22.0 + 14.0 * mid)  + t * 1.3);
    float f3 = sin((uv.x + uv.y) * (16.0 + 18.0 * high) + t * 0.7);
    float cx = uv.x + 0.5 * sin(t * 0.5);
    float cy = uv.y + 0.5 * cos(t * 0.4);
    float f4 = sin(sqrt(cx * cx + cy * cy) * (26.0 + 18.0 * bass) - t * 2.0);
    float f5 = sin((uv.x - uv.y) * (14.0 + 10.0 * mid) + t * 1.1);
    float f6 = sin(uv.x * uv.y * 38.0 + t * 0.6);
    float f7 = sin((uv.x * uv.x + uv.y * uv.y) * (12.0 + 10.0 * high) - t * 1.4);

    float v = (1.0 / 7.0) * (f1 + f2 + f3 + f4 + f5 + f6 + f7);

    // Onset injects a brief radial shock.
    float r = length(uv);
    float shock = u_onsetStrength * sin(20.0 * r - t * 12.0) * exp(-3.0 * r);
    v += shock * 0.4;

    vec3 col = palette(v * 0.5 + 0.5 + u_hueShift);

    // Saturate hot peaks with beat-driven bloom.
    col += vec3(1.0, 0.85, 0.5) * pow(max(v, 0.0), 4.0) * (0.3 + 1.2 * u_bloomAmount * u_beatPulse);

    // Vignette.
    col *= mix(1.0, 1.0 - u_vignette, smoothstep(0.4, 1.3, r));

    fragColor = vec4(col, 1.0);
}

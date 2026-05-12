#version 330 core
out vec4 fragColor;

uniform vec2  u_resolution;
uniform float u_time;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_midEnergy;
uniform float u_highEnergy;
uniform float u_onsetStrength;
uniform float u_warpAmount;
uniform float u_bloomAmount;
uniform float u_hueShift;
uniform float u_vignette;
uniform float u_showBackground;

const float TAU = 6.28318530718;

vec3 palette(float t, vec3 shift) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);
    vec3 d = vec3(0.0, 0.1, 0.2) + shift;
    return a + b * cos(TAU * (c * t + d));
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution) / min(u_resolution.x, u_resolution.y);

    // Smooth, swift domain warping.
    // Audio modulates the *intensity* of a smooth wave.
    float warpAmt = 0.05 + 0.1 * u_onsetStrength;
    float warp = warpAmt * sin(length(uv) * 8.0 - u_time * 1.5);
    uv += uv * warp;
    
    // Elastic zoom: use u_time for the "breathe" but scale the range with bass.
    // This follows the sound "swiftly" but the sin() ensures no sudden teleporting.
    float zoomPulse = 0.5 + 1.5 * u_bassEnergy;
    float zoom = 1.4 * exp(-zoomPulse * (0.6 + 0.4 * sin(u_time * 0.4)));
    
    // Smooth center exploration.
    vec2 center = vec2(-0.7452, 0.1862);
    float swayRange = 0.01 + 0.02 * u_midEnergy;
    center.x += swayRange * cos(u_time * 0.23);
    center.y += swayRange * sin(u_time * 0.19);
    
    vec2 c = center + uv * zoom;
    vec2 z = vec2(0.0);
    
    float minDist = 1000.0;
    float orbitSum = 0.0;
    
    const int MAX_ITER = 128;
    float iter = 0.0;
    bool escaped = false;
    
    for (int i = 0; i < MAX_ITER; i++) {
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        float d = min(abs(z.x), abs(z.y));
        minDist = min(minDist, d);
        orbitSum += exp(-dot(z, z));
        if (dot(z, z) > 100.0) { escaped = true; break; }
        iter += 1.0;
    }

    vec3 col;
    if (!escaped) {
        float trap = pow(clamp(1.0 - minDist * 8.0, 0.0, 1.0), 3.0);
        col = vec3(0.02, 0.01, 0.05) * (1.0 + 3.0 * u_beatPulse);
        col += vec3(0.12, 0.06, 0.25) * trap * u_bassEnergy;
        col += 0.08 * u_highEnergy * vec3(0.4, 0.7, 1.0);
    } else {
        float smoothIter = iter - log2(log2(dot(z, z))) + 4.0;
        float t = smoothIter / float(MAX_ITER);
        vec3 shift = vec3(u_hueShift, u_midEnergy * 0.2, u_highEnergy * 0.4);
        col = palette(t * 1.8 + u_time * 0.04, shift);
        float trapEffect = smoothstep(0.08, 0.0, minDist);
        col += vec3(0.7, 0.9, 1.0) * trapEffect * u_onsetStrength * (1.2 + u_bloomAmount);
        col = mix(col, vec3(1.0, 0.4, 0.1), orbitSum * 0.06 * u_midEnergy);
        float edge = smoothstep(0.07, 0.0, abs(fract(smoothIter * 0.18) - 0.5));
        col += vec3(1.0, 1.0, 1.0) * edge * 0.4 * u_beatPulse;
    }

    // Swift but smooth post-processing.
    col *= 1.0 + 0.3 * u_beatPulse;
    col += 0.15 * u_onsetStrength * vec3(1.0, 0.8, 0.5);
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, 1.0 + 0.5 * u_bassEnergy);
    col *= mix(1.0 - u_vignette, 1.0, smoothstep(1.3, 0.3, length(uv)));
    
    if (u_showBackground < 0.5 && !escaped) {
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }
    fragColor = vec4(col, 1.0);
}

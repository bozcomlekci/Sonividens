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
uniform float u_showBackground;

// History of wave amplitude, frequency, and integrated phase
uniform float u_waveHistory[64];
uniform float u_freqHistory[64];
uniform float u_phaseHistory[64];

void main() {
    vec2 p = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / min(u_resolution.x, u_resolution.y);

    // X position maps to history (0 = left/recent, 1 = right/old)
    float normX = (p.x * 0.5 + 0.5);
    
    float samplePos = clamp(normX * 63.0, 0.0, 63.0);
    int i0 = int(floor(samplePos));
    int i1 = min(i0 + 1, 63);
    float f = fract(samplePos);
    
    // Sample smoothed history
    float amp   = mix(u_waveHistory[i0], u_waveHistory[i1], f) * 0.45;
    float freq  = mix(u_freqHistory[i0], u_freqHistory[i1], f);
    float phase = mix(u_phaseHistory[i0], u_phaseHistory[i1], f);
    
    // TRUE REACTIVITY:
    // Instead of using u_time (which is constant), we use the u_phaseHistory
    // which was advanced only when sound was present.
    float curve = sin(p.x * freq - phase) * amp;
    
    float currentAmp = mix(u_waveHistory[i0], u_waveHistory[i1], f);
    float thickness = 85.0 - 40.0 * currentAmp;
    float beam = exp(-thickness * abs(p.y - curve));
    
    // CRT characteristics
    float scan = 0.94 + 0.06 * sin(gl_FragCoord.y * 1.8);
    float grid = 0.015 * step(0.985, fract(gl_FragCoord.x / 18.0)) + 0.015 * step(0.985, fract(gl_FragCoord.y / 18.0));

    vec3 bg = vec3(0.008, 0.012, 0.025);
    vec3 traceColor = mix(vec3(0.2, 1.0, 0.5), vec3(1.0, 0.8, 0.3), u_beatPulse * 0.5);
    
    vec3 color = bg + traceColor * beam * (0.8 + u_bloomAmount * 1.5);
    color += vec3(grid);
    color *= scan;

    float mask = smoothstep(1.5, 0.1, length(p));
    color *= mix(1.0 - u_vignette, 1.0, mask);

    // Background-off mode: only the beam trace survives. Everywhere the beam
    // is too dim to read is painted with the magenta colour key for the
    // layered window to make transparent.
    if (u_showBackground < 0.5 && beam < 0.05) {
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }
    fragColor = vec4(color, 1.0);
}

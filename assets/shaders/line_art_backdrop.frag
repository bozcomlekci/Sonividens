#version 330 core
// Backdrop shared by the geometry visuals (attractors, epicycles, ...). The
// visual itself is drawn on top as additive geometry by render/line_art.cpp.
out vec4 fragColor;

uniform vec2  u_resolution;
uniform float u_time;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_vignette;
uniform float u_showBackground;
uniform vec3  u_accent;   // the visual's palette colour, tints the halo

void main() {
    if (u_showBackground < 0.5) {
        // Colour key: the layered window turns this transparent.
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }

    vec2  uv = (gl_FragCoord.xy - 0.5 * u_resolution) / min(u_resolution.x, u_resolution.y);
    float r  = length(uv);

    // Near-black with a faint halo in the visual's own colour that swells
    // with the low end, so the bright lines sit in a little atmosphere.
    vec3  deep = vec3(0.004, 0.005, 0.012);
    vec3  halo = u_accent * 0.10;
    float glow = exp(-r * r * (5.0 - 1.5 * u_bassEnergy)) * (0.55 + 0.45 * u_bassEnergy + 0.25 * u_beatPulse);
    vec3  col  = deep + halo * glow;

    // Faint drifting grain keeps large flat areas from banding.
    float n = fract(sin(dot(gl_FragCoord.xy + floor(u_time * 24.0), vec2(12.9898, 78.233))) * 43758.5453);
    col += (n - 0.5) * 0.006;

    float vig = smoothstep(1.25, 0.25, r * (1.0 + u_vignette));
    fragColor = vec4(max(col * vig, 0.0), 1.0);
}

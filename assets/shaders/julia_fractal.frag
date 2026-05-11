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

const float TAU = 6.28318530718;

vec3 palette(float t) {
    // Smooth IQ-style palette in cosine form.
    vec3 a = vec3(0.5);
    vec3 b = vec3(0.5);
    vec3 c = vec3(1.0);
    vec3 d = vec3(0.00, 0.33, 0.67);
    return a + b * cos(TAU * (c * t + d));
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution) / min(u_resolution.x, u_resolution.y);

    // Bass tightens the zoom so heavy drops feel like a "push in".
    float zoom = 1.55 - 0.30 * u_bassEnergy;
    vec2  z    = uv * zoom;

    // c walks an audio-modulated path in the complex plane. The fractal
    // family changes shape continuously as c moves -- that's the morph that
    // sells the music reactivity.
    float phase  = u_time * 0.20 + u_midEnergy * 1.4;
    float radius = 0.74 + 0.09 * sin(u_time * 0.13) + 0.05 * u_onsetStrength;
    vec2  c      = vec2(radius * cos(phase), radius * sin(phase * 1.27));
    // Tiny high-frequency shimmer.
    c += 0.025 * u_highEnergy * vec2(sin(u_time * 0.9), cos(u_time * 0.7));

    // Escape-time iteration. 96 plenty for a window-sized canvas.
    const int  MAX_ITER = 96;
    const float BAIL_R2 = 64.0;
    float iter      = 0.0;
    bool  escaped   = false;
    for (int i = 0; i < MAX_ITER; ++i) {
        z = vec2(z.x * z.x - z.y * z.y, 2.0 * z.x * z.y) + c;
        if (dot(z, z) > BAIL_R2) { escaped = true; break; }
        iter += 1.0;
    }

    vec3 col;
    if (!escaped) {
        // Inside the filled Julia set: near-black with a subtle audio pulse so
        // the interior doesn't look totally dead.
        col = vec3(0.015, 0.010, 0.030) * (0.65 + 0.55 * u_beatPulse)
            + vec3(0.05, 0.02, 0.12) * u_bassEnergy * 0.25;
    } else {
        // Smooth iteration count -- continuous palette across the boundary.
        float smoothIter = iter + 1.0
                         - log(log(length(z)) * 0.7213475) * 1.4426950;
        float t = smoothIter / float(MAX_ITER);

        col  = palette(t * 1.7 + u_hueShift + u_time * 0.04);
        col *= 0.35 + 0.95 * sqrt(clamp(t, 0.0, 1.0));

        // Bright filament near the set boundary -- this is what makes a Julia
        // fractal look like a Julia fractal.
        float filament = smoothstep(0.06, 0.0, abs(t - 0.18));
        col += vec3(1.0, 0.85, 0.55) * filament * (0.55 + 0.95 * u_bloomAmount);
    }

    // Beat-driven overall brightness.
    col *= 1.0 + 0.30 * u_beatPulse;

    // Vignette.
    col *= mix(1.0 - u_vignette, 1.0, smoothstep(1.3, 0.2, length(uv)));

    if (u_showBackground < 0.5 && !escaped) {
        // Background-off paints the (mostly empty) filled interior with the
        // colour key. The fractal filaments stay visible against the desktop.
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }
    fragColor = vec4(col, 1.0);
}

#version 330 core
// Additive shading for the geometry visuals.
// u_mode: 0 = trails (line strips, faded by age)   1 = dust streaks (lines)
//         2 = heads (points)                       3 = sparks (points)
//         4 = dust dots (points, no sprite mask)   5 = guides (faint lines)
//         6 = seeds (points: filled discs, lit like beads)
in float v_age;
in float v_lead;
in float v_intensity;
in float v_depth;
in vec2  v_around;

out vec4 fragColor;

uniform float u_mode;
uniform float u_hueBase;      // palette hue
uniform float u_hueSpread;    // hue step between leads
uniform float u_saturation;   // palette saturation scale
uniform float u_rainbow;      // 1 = hue follows the angle round the palette axis
uniform float u_leadCount;
uniform float u_hueShift;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_highEnergy;
uniform float u_transparent;
uniform float u_leadEnergy[12];

vec3 hsv2rgb(vec3 c) {
    vec3 p = abs(fract(c.xxx + vec3(0.0, 2.0 / 3.0, 1.0 / 3.0)) * 6.0 - 3.0);
    return c.z * mix(vec3(1.0), clamp(p - 1.0, 0.0, 1.0), c.y);
}

// Each lead gets its own hue step around the palette hue, centred on the
// palette (or, for the rainbow palette, the hue runs round the palette
// axis); onsets (hue_shift) lean the whole palette a little.
vec3 lead_colour(float lead, float whiten) {
    float hue = u_rainbow > 0.5
              ? u_hueBase + atan(v_around.y, v_around.x) * 0.15915494
              : u_hueBase + (lead - 0.5 * (u_leadCount - 1.0)) * u_hueSpread;
    hue += clamp(u_hueShift, 0.0, 0.6) * 0.09;
    float sat = mix(0.78, 0.18, whiten) * u_saturation;
    return hsv2rgb(vec3(fract(hue), sat, 1.0));
}

float lead_energy(float lead) {
    int i = int(clamp(lead + 0.5, 0.0, 11.0));
    return u_leadEnergy[i];
}

void main() {
    int   mode   = int(u_mode + 0.5);
    float depth  = 0.45 + 0.55 * v_depth;
    float energy = 0.55 + 0.95 * lead_energy(v_lead);
    vec3  col;

    if (mode == 0) {
        // The whole trail stays visible (it draws the shape); only the
        // freshest stretch whitens toward the head.
        float fresh = 1.0 - v_age;
        float fade  = mix(0.22, 1.0, pow(fresh, 1.6));
        col  = lead_colour(v_lead, pow(fresh, 60.0)) * fade * energy * depth;
        col *= 0.34 * v_intensity * (1.0 + 0.45 * u_beatPulse);
    } else if (mode == 1 || mode == 4) {
        float fade = mix(0.35, 1.0, 1.0 - v_age);
        col  = lead_colour(v_lead, 0.25) * fade * depth * (0.6 + 0.6 * u_bassEnergy);
        col *= (mode == 1 ? 0.32 : 0.42) * v_intensity;
    } else if (mode == 5) {
        col = lead_colour(v_lead, 0.35) * depth * v_intensity * (0.8 + 0.4 * u_beatPulse);
    } else {
        vec2  d = gl_PointCoord * 2.0 - 1.0;
        float r = length(d);
        if (r > 1.0) discard;
        if (mode == 2) {
            float core = exp(-r * r * 9.0);
            float halo = exp(-r * r * 2.5) * 0.35;
            col = mix(lead_colour(v_lead, 0.0), vec3(1.0), core) * (core + halo);
            col *= v_intensity * energy;
        } else if (mode == 6) {
            // A bead lit from the upper left (gl_PointCoord's y points
            // down): brightest off centre, paler at the highlight, with a
            // soft rim so packed seeds stay apart.
            float rim   = smoothstep(1.0, 0.72, r);
            float light = clamp(1.0 - length(d - vec2(-0.3, -0.3)) * 0.75, 0.0, 1.0);
            col = lead_colour(v_lead, 0.35 * light * light) * rim * (0.35 + 0.65 * light);
            col *= v_intensity * energy;
        } else {
            // Expanding ring + quick flash at the emission point.
            float t     = clamp(v_age, 0.0, 1.0);
            float ring  = exp(-pow((r - 0.15 - 0.75 * t) * 9.0, 2.0)) * (1.0 - t);
            float flash = exp(-r * r * 14.0) * pow(1.0 - t, 3.0);
            col = lead_colour(v_lead, 0.45 + 0.4 * u_highEnergy) * (ring * 0.9 + flash * 1.6);
            col *= v_intensity;
        }
    }

    if (u_transparent > 0.5) {
        // Colour-keyed window: fragments overwrite the key colour instead of
        // adding to it, so drop faint ones (they would read as dark specks)
        // and lift the rest to a visible brightness.
        float lum = max(col.r, max(col.g, col.b));
        if (lum < 0.05) discard;
        col = col / lum * clamp(0.35 + lum * 1.6, 0.0, 1.0);
    }

    fragColor = vec4(col, 1.0);
}

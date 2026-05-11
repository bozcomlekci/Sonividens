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
uniform float u_exitButtonAlpha;
uniform float u_rotYaw;
uniform float u_rotPitch;
uniform float u_showBackground;

const float PI  = 3.14159265359;
const float TAU = 6.28318530718;

// Apply user yaw (around Y) then pitch (around X). Used by both the SDF and
// the surface shading so the geography and the bump pattern stay registered.
vec3 applyRotation(vec3 p) {
    float cy = cos(u_rotYaw),   sy = sin(u_rotYaw);
    float cp = cos(u_rotPitch), sp = sin(u_rotPitch);
    float xr = cy * p.x - sy * p.z;
    float zr = sy * p.x + cy * p.z;
    float yr = cp * p.y - sp * zr;
    float zr2 = sp * p.y + cp * zr;
    return vec3(xr, yr, zr2);
}

// --- Earth Geography Bitmask (64x16) -----------------------------------------
const uvec2 earth_map[16] = uvec2[](
    uvec2(0x00000000u, 0x00000000u), uvec2(0x00000000u, 0x00000000u),
    uvec2(0x0000001Cu, 0x00000000u), uvec2(0x1F00007Fu, 0xFFE00000u),
    uvec2(0x3FE001FF, 0xFFFF0000u), uvec2(0x3FF003FF, 0xFFFFC000u),
    uvec2(0x1FF807FF, 0xFFFFE000u), uvec2(0x07F807FF, 0xFFFFE000u),
    uvec2(0x03FC03FF, 0xFFFC0000u), uvec2(0x01FC01FF, 0xFFF00000u),
    uvec2(0x00F8007F, 0xFE001000u), uvec2(0x00700000, 0x00001000u),
    uvec2(0x00000000u, 0x00000000u), uvec2(0x00000000u, 0x00000000u),
    uvec2(0x00000000u, 0x00000000u), uvec2(0xFFFFFFFFu, 0xFFFFFFFFu)
);

float hash13(vec3 p) {
    p  = fract(p * 0.3183099 + vec3(0.1, 0.2, 0.3));
    p *= 17.0;
    return fract(p.x * p.y * p.z * (p.x + p.y + p.z));
}

float snoise3(vec3 x) {
    vec3 i = floor(x);
    vec3 f = fract(x);
    f = f * f * (3.0 - 2.0 * f);
    float a = hash13(i + vec3(0.0, 0.0, 0.0));
    float b = hash13(i + vec3(1.0, 0.0, 0.0));
    float c = hash13(i + vec3(0.0, 1.0, 0.0));
    float d = hash13(i + vec3(1.0, 1.0, 0.0));
    float e = hash13(i + vec3(0.0, 0.0, 1.0));
    float g = hash13(i + vec3(1.0, 0.0, 1.0));
    float h = hash13(i + vec3(0.0, 1.0, 1.0));
    float k = hash13(i + vec3(1.0, 1.0, 1.0));
    return mix(mix(mix(a, b, f.x), mix(c, d, f.x), f.y),
               mix(mix(e, g, f.x), mix(h, k, f.x), f.y), f.z) * 2.0 - 1.0;
}

float fbm(vec3 p, int octaves) {
    float v = 0.0;
    float amp = 0.5;
    for (int i = 0; i < octaves; ++i) {
        v += snoise3(p) * amp;
        p *= 2.05;
        amp *= 0.5;
    }
    return v;
}

float getBit(int x, int y) {
    x = x % 64; if (x < 0) x += 64;
    y = clamp(y, 0, 15);
    if (x < 32) return float((earth_map[y].x >> (31 - x)) & 1u);
    else        return float((earth_map[y].y >> (63 - x)) & 1u);
}

float getGeography(vec3 p, bool highDetail) {
    float lon = (atan(p.z, p.x) / TAU) + 0.5;
    float lat = (asin(p.y / (length(p) + 1e-6)) / PI) + 0.5;
    vec2 uv = vec2(lon, 1.0 - lat);
    vec2 g = uv * vec2(63.0, 15.0);
    ivec2 i = ivec2(floor(g));
    vec2 f = fract(g);
    float baseLand = mix(mix(getBit(i.x, i.y), getBit(i.x + 1, i.y), f.x),
                         mix(getBit(i.x, i.y + 1), getBit(i.x + 1, i.y + 1), f.x), f.y);
    if (!highDetail) return baseLand;
    float detail = fbm(p * 2.2, 5);
    return baseLand + (detail - 0.5) * 0.35;
}

float sphereSdf(vec3 p, bool highDetail, out float bumpVal) {
    // User-controlled rotation replaces the previous u_time * 0.10 auto-spin.
    vec3 q = applyRotation(p);
    float geo = getGeography(q, highDetail);
    float land = smoothstep(0.48, 0.52, geo);
    float n_mid = highDetail ? 0.5 + 0.5 * snoise3(q * 4.0 + vec3(u_time * 0.2)) : 0.5;
    float n_high = highDetail ? 0.5 + 0.5 * snoise3(q * 11.0 + vec3(u_time * 0.5)) : 0.5;
    float bumpBase = 0.08 * land * u_bassEnergy + 0.04 * n_mid * u_midEnergy + 0.02 * n_high * u_highEnergy;
    bumpVal = bumpBase * (1.0 + 0.25 * u_onsetStrength);
    return length(p) - (1.0 + bumpVal);
}

float sceneSdf(vec3 p) {
    float b;
    return sphereSdf(p, false, b);
}

vec3 calcNormal(vec3 p) {
    const float e = 0.002;
    return normalize(vec3(
        sceneSdf(p + vec3(e, 0.0, 0.0)) - sceneSdf(p - vec3(e, 0.0, 0.0)),
        sceneSdf(p + vec3(0.0, e, 0.0)) - sceneSdf(p - vec3(0.0, e, 0.0)),
        sceneSdf(p + vec3(0.0, 0.0, e)) - sceneSdf(p - vec3(0.0, 0.0, e))));
}

vec3 getParticles(vec3 ro, vec3 rd) {
    vec3 acc = vec3(0.0);
    float depth = 20.0;
    vec3 p = ro + rd * depth;
    p.xy += vec2(sin(u_time * 0.05), cos(u_time * 0.04)) * 3.0;
    vec3 g = floor(p * 2.5);
    vec3 f = fract(p * 2.5) - 0.5;
    float h = hash13(g);
    if (h > 0.98) {
        float glow = smoothstep(0.08, 0.0, length(f));
        acc += vec3(0.8, 0.9, 1.0) * glow * (0.4 + 0.8 * u_beatPulse) * h * 1.5;
    }
    return acc;
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / max(min(u_resolution.x, u_resolution.y), 1.0);
    // Camera pulled back so the globe doesn't crop at the rounded corners.
    vec3 ro = vec3(0.0, 0.0, 10.5);
    vec3 rd = normalize(vec3(uv.x, uv.y, -3.2));

    float t = 0.0;
    vec3 pos = ro;
    bool hit = false;
    float bumpFactor = 0.0;
    for (int i = 0; i < 64; ++i) {
        pos = ro + rd * t;
        float d = sphereSdf(pos, false, bumpFactor);
        if (d < 0.001) { hit = true; break; }
        if (t > 15.0) break;
        t += d * 0.98;
    }

    vec3 col = vec3(0.002, 0.003, 0.005);
    col += getParticles(ro, rd) * (0.6 + 1.2 * u_bloomAmount);

    if (hit) {
        sphereSdf(pos, true, bumpFactor);
        vec3 n = calcNormal(pos);
        // Same rotation the SDF used -- keeps geography and shading aligned.
        vec3 localPos = applyRotation(pos);
        float h_val = getGeography(localPos, true);
        bool isLand = h_val > 0.5;
        float moisture = 0.5 + 0.5 * snoise3(localPos * 4.0 + vec3(2.0));
        float cloud    = 0.5 + 0.5 * fbm(localPos * 2.0 + vec3(u_time * 0.04), 4);

        // Slightly desaturated, photo-reference-ish palette.
        vec3 waterDeep    = vec3(0.005, 0.020, 0.10);
        vec3 waterShallow = vec3(0.04,  0.30,  0.55);
        vec3 landSand     = vec3(0.78,  0.70,  0.50);
        vec3 landGrass    = vec3(0.18,  0.42,  0.10);
        vec3 landForest   = vec3(0.06,  0.22,  0.04);
        vec3 landRock     = vec3(0.40,  0.35,  0.28);
        vec3 snow         = vec3(0.95,  0.97,  1.00);

        vec3 terrain;
        if (!isLand) {
            terrain = mix(waterShallow, waterDeep, clamp((0.5 - h_val) * 5.0, 0.0, 1.0));
        } else {
            float elevation = (h_val - 0.5) * 3.5;
            if (elevation < 0.1)      terrain = mix(landSand,   landGrass,  elevation * 10.0);
            else if (elevation < 0.4) terrain = mix(landGrass,  landForest, (elevation - 0.1) * 3.33);
            else if (elevation < 0.7) terrain = mix(landForest, landRock,   (elevation - 0.4) * 3.33);
            else                      terrain = mix(landRock,   snow,       clamp((elevation - 0.7) * 4.0, 0.0, 1.0));
            // Polar ice caps.
            terrain = mix(terrain, snow, smoothstep(0.6, 0.9, abs(localPos.y)) * 0.85);
            // Dry equatorial-ish deserts where moisture is low.
            terrain = mix(terrain, landSand, smoothstep(0.35, -0.3, abs(localPos.y)) * (1.0 - moisture) * 0.5);
        }

        // Cloud cover -- denser clouds dominate the surface colour.
        float cloudDensity = smoothstep(0.48, 0.85, cloud);
        terrain = mix(terrain, snow * 0.95, cloudDensity * (0.55 + 0.30 * u_highEnergy));

        // ----- Lighting --------------------------------------------------------
        // Slightly off-axis sun so the terminator runs diagonally, like the
        // classic blue-marble photos.
        vec3 l    = normalize(vec3(0.85, 0.35, 0.40));
        vec3 v    = -rd;
        vec3 hVec = normalize(l + v);

        float NdL     = dot(n, l);
        float dayMask = smoothstep(-0.12, 0.18, NdL);     // 0 = night, 1 = day
        float diffuse = max(NdL, 0.0);

        // Cloud shadow on the lit surface -- thick cloud dims what's below.
        float shadow = 1.0 - cloudDensity * 0.40 * dayMask;
        vec3  litCol = terrain * shadow * (0.05 + 0.95 * diffuse);

        // Sun glint: very tight + bright over water (a true highlight), broad
        // and dim over land (matte).
        float spec    = pow(max(dot(n, hVec), 0.0), isLand ? 16.0 : 220.0);
        vec3  specCol = vec3(1.0, 0.95, 0.85) * spec
                      * (isLand ? 0.08 : 0.95) * dayMask * (0.6 + u_bloomAmount);

        // Rayleigh-like blue atmosphere on the lit limb. Fresnel pulls the
        // blue toward the silhouette; dayMask suppresses it on the night side.
        float fresnel  = pow(1.0 - max(dot(n, v), 0.0), 2.5);
        vec3  airBlue  = vec3(0.30, 0.60, 1.00);
        vec3  atmosLit = airBlue * fresnel * dayMask * 0.95;

        // Warm reddish band where the surface is grazing the sun -- sunset on
        // the terminator. Peaks where NdL is just barely positive.
        float term     = smoothstep(0.18, -0.05, abs(NdL));
        vec3  sunsetCol = vec3(1.0, 0.45, 0.18) * term * (1.0 - dayMask * 0.5) * 0.55;

        // Night-side detail: pinprick city lights on land, very faint blue
        // ambient on water. Cities only show where it's actually dark.
        float night = 1.0 - dayMask;
        vec3  nightLights = vec3(0.0);
        if (isLand) {
            float city = step(0.972, hash13(floor(localPos * 32.0)));
            nightLights = vec3(1.00, 0.78, 0.40) * city * night
                        * (1.0 - cloudDensity * 0.7) * 1.6;
        }
        vec3 nightAmbient = (isLand ? vec3(0.012, 0.012, 0.018)
                                    : vec3(0.005, 0.010, 0.020)) * night;

        col = litCol + specCol + atmosLit + sunsetCol + nightLights + nightAmbient;

        // Very mild beat pulse -- enough to feel reactive without breaking the
        // realistic look.
        col *= 1.0 + 0.06 * u_beatPulse;
    }
    else {
        // Outside the silhouette: thin Rayleigh halo so the planet has an
        // atmosphere visible against space. Falls off quickly.
        float planetUV = length(uv) - 0.30;   // 0 = at the limb (approx)
        float haloT    = smoothstep(0.12, 0.0, planetUV);
        // Brighter on the lit side -- project the sun direction to screen.
        vec3  lScreen  = normalize(vec3(0.85, 0.35, 0.0));
        float litSide  = clamp(dot(normalize(vec3(uv, 0.0)), lScreen) * 0.5 + 0.5, 0.0, 1.0);
        col += vec3(0.22, 0.50, 0.95) * pow(haloT, 1.6) * (0.45 + 0.85 * litSide);
    }

    float mask = length(uv);
    col *= mix(1.0, 1.0 - u_vignette, smoothstep(0.5, 1.5, mask));

    if (u_showBackground < 0.5 && !hit) {
        // Background off: stars + dark fill become the magenta colour key,
        // which the layered window renders fully transparent. The globe keeps
        // its full shading.
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
    } else {
        fragColor = vec4(col, 1.0);
    }

    // Render Exit Button (X) in top-right
    if (u_exitButtonAlpha > 0.0) {
        vec2 cross_p = (gl_FragCoord.xy - u_resolution.xy + vec2(40.0, 40.0)) / 25.0;
        float d_x = min(abs(cross_p.x - cross_p.y), abs(cross_p.x + cross_p.y));
        float x_mask = smoothstep(0.18, 0.05, d_x) * step(length(cross_p), 1.0);
        fragColor = mix(fragColor, vec4(1.0, 0.1, 0.1, 1.0), x_mask * u_exitButtonAlpha);
    }
}

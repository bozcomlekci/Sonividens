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
uniform float u_rotYaw;
uniform float u_rotPitch;
uniform float u_showBackground;  // 1.0 = paint starfield, 0.0 = colour key

// Apply user yaw (around Y) then pitch (around X) to a world-space point so
// that the noise field follows the right-mouse-drag rotation supplied by App.
vec3 applyRotation(vec3 p) {
    float cy = cos(u_rotYaw),   sy = sin(u_rotYaw);
    float cp = cos(u_rotPitch), sp = sin(u_rotPitch);
    float xr = cy * p.x - sy * p.z;
    float zr = sy * p.x + cy * p.z;
    float yr = cp * p.y - sp * zr;
    float zr2 = sp * p.y + cp * zr;
    return vec3(xr, yr, zr2);
}

// --- noise & math primitives -------------------------------------------------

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

float fbm2(vec3 p) {
    float v = snoise3(p) * 0.5;
    v += snoise3(p * 2.07) * 0.25;
    return v;
}

// --- displaced sphere SDF ----------------------------------------------------

float sphereSdf(vec3 p) {
    // Rotation comes from u_rotYaw / u_rotPitch (right-mouse drag, momentum
    // managed in App). No time-based auto-spin: the sphere sits still until
    // the user grabs it, which is what "rotatable" means here.
    vec3 q = applyRotation(p);

    // Three frequency bands of noise drive the surface deformation. All three
    // are evaluated on every raymarch step -- gating them off (the previous
    // `highDetail=false` path) produced a smooth, uniformly inflating ball.
    float n_low  = 0.5 + 0.5 * fbm2(q * 1.5);
    float n_mid  = 0.5 + 0.5 * snoise3(q * 4.0  + vec3(u_time * 0.3));
    float n_high = 0.5 + 0.5 * snoise3(q * 11.0 + vec3(u_time * 0.6));

    float bump = 0.45 * n_low  * u_bassEnergy
               + 0.28 * n_mid  * u_midEnergy
               + 0.14 * n_high * u_highEnergy;

    bump *= (1.0 + 0.4 * u_onsetStrength);
    return length(p) - (1.0 + bump);
}

float sceneSdf(vec3 p) {
    return sphereSdf(p);
}

vec3 calcNormal(vec3 p) {
    const float e = 0.005;
    return normalize(vec3(
        sceneSdf(p + vec3(e, 0.0, 0.0)) - sceneSdf(p - vec3(e, 0.0, 0.0)),
        sceneSdf(p + vec3(0.0, e, 0.0)) - sceneSdf(p - vec3(0.0, e, 0.0)),
        sceneSdf(p + vec3(0.0, 0.0, e)) - sceneSdf(p - vec3(0.0, 0.0, e))));
}

vec3 hueRotate(vec3 c, float h) {
    const mat3 yiq = mat3(0.299, 0.587, 0.114,
                          0.596, -0.274, -0.322,
                          0.211, -0.523, 0.312);
    const mat3 rgb = mat3(1.0, 0.956, 0.621,
                          1.0, -0.272, -0.647,
                          1.0, -1.106, 1.703);
    vec3 yiqv = c * yiq;
    float s = sin(h), co = cos(h);
    vec2 rotated = mat2(co, -s, s, co) * vec2(yiqv.y, yiqv.z);
    yiqv.y = rotated.x;
    yiqv.z = rotated.y;
    return yiqv * rgb;
}

vec3 getParticles(vec3 ro, vec3 rd) {
    vec3 acc = vec3(0.0);
    float depth = 25.0;
    vec3 p = ro + rd * depth;
    p.xy += vec2(sin(u_time * 0.06), cos(u_time * 0.05)) * 3.5;
    vec3 g = floor(p * 2.5);
    vec3 f = fract(p * 2.5) - 0.5;
    float h = hash13(g);
    if (h > 0.985) {
        float glow = smoothstep(0.07, 0.0, length(f));
        acc += vec3(0.5, 0.7, 1.0) * glow * (0.3 + 1.2 * u_beatPulse) * h * 1.8;
    }
    return acc;
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution.xy) / max(min(u_resolution.x, u_resolution.y), 1.0);

    // Camera pulled back from 8.0 -> 10.0 so the unit sphere (plus audio-bump
    // overshoot) no longer crops at the rounded-window corners.
    vec3 ro = vec3(0.0, 0.0, 10.0);
    vec3 rd = normalize(vec3(uv.x, uv.y, -3.0));

    // Space background
    vec3 bg = vec3(0.002, 0.004, 0.012);
    bg += getParticles(ro, rd) * (0.5 + 1.5 * u_bloomAmount);
    
    float t = 0.0;
    bool hitSurface = false;
    vec3 pos;
    for (int i = 0; i < 70; ++i) {
        pos = ro + rd * t;
        float d = sceneSdf(pos);
        if (d < 0.001) { hitSurface = true; break; }
        if (t > 15.0) break;
        t += d * 0.95;
    }

    vec3 col = bg;

    if (hitSurface) {
        vec3 n = calcNormal(pos);
        vec3 v = -rd;
        vec3 l = normalize(vec3(0.8, 0.6, 0.4));   // key light direction

        // --- Refract into the body and trace forward until we exit. ----------
        // 1/IOR = 1/1.3 ~ 0.77 -> glass-ish bending.
        vec3 refracted = refract(rd, n, 0.77);
        if (dot(refracted, refracted) < 0.0001) refracted = rd; // TIR fallback

        float t_inside = 0.02;
        vec3  exitPos  = pos;
        for (int i = 0; i < 40; ++i) {
            exitPos = pos + refracted * t_inside;
            float d = sceneSdf(exitPos);
            // Inside the body SDF is negative; cross 0 => we are leaving.
            if (d > -0.001) break;
            t_inside += max(-d, 0.02) * 0.9;
            if (t_inside > 4.0) break;
        }
        float thickness = t_inside;

        // Re-refract on the way out so we sample the background as if light
        // bent through the sphere instead of going straight.
        vec3 nExit   = calcNormal(exitPos);
        vec3 exitRay = refract(refracted, -nExit, 1.3);
        if (dot(exitRay, exitRay) < 0.0001) exitRay = refracted;

        // Sample the same procedural background through the body so the user
        // can SEE stars on the far side of the sphere -- that's what sells
        // "translucent" more than any lighting trick.
        vec3 throughBg = vec3(0.002, 0.004, 0.012)
                       + getParticles(exitPos, exitRay) * (0.5 + 1.5 * u_bloomAmount);

        // Beer-Lambert absorption through the body. Warm tint => the sphere
        // looks like tinted wax / amber, with the bg color shifted on exit.
        vec3  absorption  = vec3(0.50, 0.28, 0.18);
        vec3  transmit    = exp(-absorption * thickness * 1.4);
        vec3  throughCol  = throughBg * transmit;

        // --- Subsurface scattering --------------------------------------------
        // Back-lit term: bright where the key light enters the back of the
        // sphere and exits toward the camera (classic "ear lit from behind").
        float backLight = pow(max(dot(l, rd) * 0.5 + 0.5, 0.0), 4.0);
        vec3  sssTint   = hueRotate(vec3(1.0, 0.55, 0.30), (u_hueShift + 0.5) * 6.28);
        vec3  sss       = sssTint * backLight * exp(-thickness * 1.1)
                        * (0.8 + 2.5 * u_bassEnergy);

        // Soft omnidirectional inner glow -- approximates multi-bounce scatter.
        vec3  innerGlow = sssTint * exp(-thickness * 0.55)
                        * (0.18 + 0.55 * u_beatPulse);

        // --- Surface shading (specular + fresnel rim) -------------------------
        vec3  hVec     = normalize(l + v);
        float specular = pow(max(dot(n, hVec), 0.0), 96.0);
        float fresnel  = pow(1.0 - max(dot(n, v), 0.0), 3.0);
        vec3  rimTint  = hueRotate(vec3(0.55, 0.78, 1.10), u_hueShift * 6.28);

        // Compose: refracted bg + SSS, with the fresnel-driven rim and a
        // tight specular highlight layered on top. No mix() with the surface
        // body color -- the body IS the transmitted light.
        col  = throughCol + sss + innerGlow;
        col += rimTint * fresnel * (0.55 + 0.85 * u_highEnergy);
        col += vec3(1.0, 0.95, 0.80) * specular * (0.55 + 1.2 * u_bloomAmount);
    }

    col *= (1.0 + u_beatPulse * 0.4);
    float r = length(uv);
    col *= mix(1.0, 1.0 - u_vignette, smoothstep(0.4, 1.6, r));

    // Background-off mode: every non-surface pixel becomes the magenta colour
    // key, which the layered window renders fully transparent. Surface pixels
    // keep their refraction + SSS so the sphere appears to float on desktop.
    if (u_showBackground < 0.5 && !hitSurface) {
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }
    fragColor = vec4(col, 1.0);
}

#version 330 core
out vec4 fragColor;

uniform vec2  u_resolution;
uniform float u_time;
uniform float u_beatPulse;
uniform float u_bassEnergy;
uniform float u_midEnergy;
uniform float u_highEnergy;
uniform float u_onsetStrength;
uniform float u_rotYaw;
uniform float u_rotPitch;
uniform float u_showBackground;
uniform float u_bloomAmount;
uniform float u_hueShift;

uniform float u_bandSubBass;
uniform float u_bandBass;
uniform float u_bandLowMid;
uniform float u_bandMid;
uniform float u_bandPresence;
uniform float u_bandHigh;

const float MAX_DIST = 12.0;
const float SURF_DIST = 0.0015;

float mandelbulb(vec3 p) {
    vec3 z = p;
    float dr = 1.0;
    float r = 0.0;
    
    // Smooth, swift power sway. 
    // The base power moves slowly, and audio expands the range of the sway.
    float powerSway = 1.5 + 3.0 * u_bassEnergy;
    float power = 7.0 + powerSway * sin(u_time * 0.25 + u_midEnergy * 0.2);
    
    // Folding offset: follow high-freq energy but wrap in sin() for smoothness.
    vec3 offset = vec3(0.08 * u_bandHigh) * sin(u_time * 1.8 + p * 2.0);
    
    for (int i = 0; i < 11; i++) {
        r = length(z);
        if (r > 2.0) break;
        float theta = acos(z.z / r);
        float phi = atan(z.y, z.x);
        dr = pow(r, power - 1.0) * power * dr + 1.0;
        float zr = pow(r, power);
        theta = theta * power;
        phi = phi * power;
        z = zr * vec3(sin(theta) * cos(phi), sin(phi) * sin(theta), cos(theta));
        z += p + offset;
    }
    return 0.5 * log(r) * r / dr;
}

float scene(vec3 p) {
    return mandelbulb(p);
}

vec3 getNormal(vec3 p) {
    vec2 e = vec2(0.0004, 0.0);
    return normalize(vec3(
        scene(p + e.xyy) - scene(p - e.xyy),
        scene(p + e.yxy) - scene(p - e.yxy),
        scene(p + e.yyx) - scene(p - e.yyx)
    ));
}

void main() {
    vec2 uv = (gl_FragCoord.xy - 0.5 * u_resolution) / min(u_resolution.x, u_resolution.y);
    
    // Smooth camera motion. Yaw and Pitch sway is scaled by energy.
    vec3 ro = vec3(0, 0, -2.8);
    float yawSway = 0.1 + 0.2 * u_highEnergy;
    float yaw = u_rotYaw + u_time * 0.15 + yawSway * sin(u_time * 0.6);
    float pitchSway = 0.2 * u_midEnergy;
    float pitch = u_rotPitch + 0.3 * sin(u_time * 0.15) + pitchSway * cos(u_time * 0.4);
    
    mat3 rotY = mat3(cos(yaw), 0, sin(yaw), 0, 1, 0, -sin(yaw), 0, cos(yaw));
    mat3 rotX = mat3(1, 0, 0, 0, cos(pitch), -sin(pitch), 0, sin(pitch), cos(pitch));
    ro = rotY * rotX * ro;
    
    vec3 lookat = vec3(0, 0, 0);
    vec3 f = normalize(lookat - ro);
    vec3 r = normalize(cross(vec3(0, 1, 0), f));
    vec3 u = cross(f, r);
    vec3 rd = normalize(f + uv.x * r + uv.y * u);
    
    float t = 0.0;
    bool hit = false;
    int steps = 0;
    for (int i = 0; i < 110; i++) {
        vec3 p = ro + rd * t;
        float d = scene(p);
        if (d < SURF_DIST) { hit = true; break; }
        if (t > MAX_DIST) break;
        t += d;
        steps++;
    }
    
    vec3 col = vec3(0);
    if (hit) {
        vec3 p = ro + rd * t;
        vec3 n = getNormal(p);
        vec3 lp1 = normalize(vec3(1, 2, -1));
        float diff1 = dot(n, lp1) * 0.5 + 0.5;
        
        vec3 c1 = mix(vec3(0.05, 0.1, 0.4), vec3(0.5, 0.1, 0.5), u_bandSubBass);
        vec3 c2 = mix(vec3(0.8, 0.3, 0.1), vec3(0.1, 0.8, 0.3), u_bandMid);
        vec3 baseCol = mix(c1, c2, diff1);
        
        col = baseCol * (1.0 - float(steps) / 110.0);
        float rim = 1.0 - max(0.0, dot(n, -rd));
        col += pow(rim, 4.0) * vec3(0.5, 0.8, 1.0) * (0.4 + 1.2 * u_highEnergy);
        vec3 ref = reflect(rd, n);
        float spec = pow(max(0.0, dot(ref, lp1)), 64.0);
        col += spec * 0.5 * (1.0 + u_bloomAmount);
        col += 0.12 * u_beatPulse * vec3(1.0, 0.8, 0.6);
    } else {
        col = vec3(0.005, 0.005, 0.015);
        col += 0.02 * u_bandHigh * vec3(0.3, 0.5, 1.0) * sin(uv.x * 4.0 + u_time);
        col += 0.015 * u_onsetStrength * vec3(1.0, 0.4, 0.7) * cos(uv.y * 3.0 - u_time * 0.4);
    }
    
    col *= (1.0 + 0.3 * u_beatPulse);
    col *= (1.0 + 0.2 * u_bloomAmount);
    float l = dot(col, vec3(0.299, 0.587, 0.114));
    col = mix(vec3(l), col, 1.0 + 0.4 * u_bassEnergy);
    
    if (u_showBackground < 0.5 && !hit) {
        fragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }
    fragColor = vec4(col, 1.0);
}

#version 330 core
// Shared vertex stage for the geometry visuals (attractors, epicycles, ...):
// see render/line_art.cpp.
// a_info = (age 0..1 [0 = newest], lead index, point size px, intensity).
layout (location = 0) in vec3 a_pos;
layout (location = 1) in vec4 a_info;

uniform mat3  u_view;        // rotation * scale: world -> unit camera space
uniform vec3  u_center;      // world-space point placed at the screen centre
uniform float u_aspect;      // width / height
uniform float u_focal;       // 1 / tan(fov / 2)
uniform float u_camDist;     // camera distance in unit space
uniform float u_pixelScale;  // framebuffer height / 1080
uniform vec3  u_hueE1;       // basis perpendicular to the rainbow palette's axis
uniform vec3  u_hueE3;

out float v_age;
out float v_lead;
out float v_intensity;
out float v_depth;
out vec2  v_around;          // position round the rainbow axis (the angle is taken per fragment)

void main() {
    vec3  q = a_pos - u_center;
    vec3  p = u_view * q;
    float w = max(u_camDist - p.z, 0.25);

    // Square canvas regardless of window shape: fit to the short side.
    vec2 scale = u_aspect >= 1.0 ? vec2(1.0 / u_aspect, 1.0) : vec2(1.0, u_aspect);
    gl_Position = vec4(p.xy * u_focal * scale, 0.0, w);

    gl_PointSize = max(1.0, a_info.z * u_pixelScale * (u_camDist / w));

    v_age       = a_info.x;
    v_lead      = a_info.y;
    v_intensity = a_info.w;
    v_depth     = clamp(0.5 + 0.5 * p.z, 0.0, 1.0);   // 1 = nearest the viewer
    v_around    = vec2(dot(q, u_hueE1), dot(q, u_hueE3));
}

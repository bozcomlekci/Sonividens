#include "render/line_art.hpp"

#include "render/gl.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>

namespace sonividens::render {
namespace {

constexpr float kCamDist = 3.0f;
constexpr float kFocal   = 2.75f;   // ~40 degree vertical field of view

Mat3 mul(const Mat3& a, const Mat3& b) {
    Mat3 r {};
    for (int c = 0; c < 3; ++c)
        for (int row = 0; row < 3; ++row)
            r[c * 3 + row] = a[0 * 3 + row] * b[c * 3 + 0] +
                             a[1 * 3 + row] * b[c * 3 + 1] +
                             a[2 * 3 + row] * b[c * 3 + 2];
    return r;
}

Mat3 from_rows(const Vec3f& r0, const Vec3f& r1, const Vec3f& r2) {
    return {r0.x, r1.x, r2.x, r0.y, r1.y, r2.y, r0.z, r1.z, r2.z};
}

Vec3f cross(const Vec3f& a, const Vec3f& b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

Vec3f normalize(const Vec3f& v) {
    const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    if (!(len > 0.0f)) return {0.0f, 1.0f, 0.0f};
    return {v.x / len, v.y / len, v.z / len};
}

Mat3 rot_y(float a) {
    const float c = std::cos(a), s = std::sin(a);
    return from_rows({c, 0, s}, {0, 1, 0}, {-s, 0, c});
}

Mat3 rot_x(float a) {
    const float c = std::cos(a), s = std::sin(a);
    return from_rows({1, 0, 0}, {0, c, -s}, {0, s, c});
}

} // namespace

void perpendicular_basis(const Vec3f& axis, Vec3f& e1, Vec3f& e3) {
    const Vec3f e2     = normalize(axis);
    const Vec3f helper = std::fabs(e2.x) < 0.9f ? Vec3f {1.0f, 0.0f, 0.0f} : Vec3f {0.0f, 1.0f, 0.0f};
    e1 = normalize(cross(e2, helper));
    e3 = cross(e1, e2);
}

Mat3 orbit_view(const Vec3f& up_axis, float yaw, float pitch, float scale) {
    // Right-handed basis with the up axis as its second row: rows (e1, e2,
    // e3) with e3 = e1 x e2, so the attractor is never mirrored.
    Vec3f e1, e3;
    perpendicular_basis(up_axis, e1, e3);
    const Vec3f e2 = normalize(up_axis);
    Mat3 view = mul(rot_x(pitch), mul(rot_y(yaw), from_rows(e1, e2, e3)));
    for (float& m : view) m *= scale;
    return view;
}

Mat3 plane_view(float yaw, float pitch, float scale) {
    Mat3 view = mul(rot_x(pitch), rot_y(yaw));
    for (float& m : view) m *= scale;
    return view;
}

std::array<float, 3> hsv_to_rgb(float h, float s, float v) {
    h = h - std::floor(h);
    auto channel = [&](float offset) {
        float k = std::fmod(h * 6.0f + offset, 6.0f);
        float p = std::clamp(std::fabs(k - 3.0f) - 1.0f, 0.0f, 1.0f);
        return v * (1.0f - s + s * p);
    };
    return {channel(0.0f), channel(4.0f), channel(2.0f)};
}

bool LineArtRenderer::init(unsigned int program) {
    using namespace gl;
    if (program == 0) return false;
    program_ = program;

    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(LineVertex),
                          reinterpret_cast<void*>(offsetof(LineVertex, x)));
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(LineVertex),
                          reinterpret_cast<void*>(offsetof(LineVertex, age)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);
    return true;
}

void LineArtRenderer::draw(const std::vector<LineVertex>& vertices,
                           const std::vector<LineBatch>&  batches,
                           const LineArtFrame&            frame,
                           int width, int height) {
    using namespace gl;
    if (program_ == 0 || width <= 0 || height <= 0 || vertices.empty()) return;

    glUseProgram(program_);
    auto loc = [&](const char* name) { return glGetUniformLocation(program_, name); };
    glUniformMatrix3fv(loc("u_view"), 1, GL_FALSE, frame.view.data());
    glUniform3f(loc("u_center"), frame.center.x, frame.center.y, frame.center.z);
    glUniform1f(loc("u_aspect"), static_cast<float>(width) / static_cast<float>(height));
    glUniform1f(loc("u_focal"), kFocal);
    glUniform1f(loc("u_camDist"), kCamDist);
    glUniform1f(loc("u_pixelScale"), static_cast<float>(height) / 1080.0f);
    glUniform1f(loc("u_hueBase"), frame.palette.hue_base);
    glUniform1f(loc("u_hueSpread"), frame.palette.hue_spread);
    glUniform1f(loc("u_saturation"), frame.palette.saturation);
    glUniform1f(loc("u_rainbow"), frame.palette.rainbow ? 1.0f : 0.0f);
    {
        Vec3f e1, e3;
        perpendicular_basis(frame.hue_axis, e1, e3);
        glUniform3f(loc("u_hueE1"), e1.x, e1.y, e1.z);
        glUniform3f(loc("u_hueE3"), e3.x, e3.y, e3.z);
    }
    glUniform1f(loc("u_leadCount"), static_cast<float>(std::max(frame.lead_count, 1)));
    glUniform1f(loc("u_hueShift"), frame.hue_shift);
    glUniform1f(loc("u_beatPulse"), frame.beat);
    glUniform1f(loc("u_bassEnergy"), frame.bass);
    glUniform1f(loc("u_highEnergy"), frame.high);
    glUniform1f(loc("u_transparent"), frame.transparent ? 1.0f : 0.0f);
    glUniform1fv(loc("u_leadEnergy"), static_cast<GLsizei>(frame.lead_energy.size()),
                 frame.lead_energy.data());
    const int mode_loc = loc("u_mode");

    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(vertices.size() * sizeof(LineVertex)),
                 vertices.data(), GL_DYNAMIC_DRAW);

    glEnable(GL_BLEND);
    // Additive light on the dark backdrop; on the colour-keyed transparent
    // backdrop fragments overwrite instead (adding would tint the key colour).
    if (frame.transparent) glBlendFunc(GL_ONE, GL_ZERO);
    else                   glBlendFunc(GL_ONE, GL_ONE);
    glEnable(GL_PROGRAM_POINT_SIZE);
    glEnable(GL_POINT_SPRITE);   // gl_PointCoord on compatibility contexts
    (void)glGetError();          // GL_POINT_SPRITE is an invalid enum on core contexts

    for (const LineBatch& b : batches) {
        if (b.count <= 0) continue;
        glUniform1f(mode_loc, static_cast<float>(static_cast<int>(b.mode)));
        glDrawArrays(b.primitive, b.first, b.count);
    }

    glDisable(GL_PROGRAM_POINT_SIZE);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
}

} // namespace sonividens::render

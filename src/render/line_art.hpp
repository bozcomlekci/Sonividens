#pragma once

#include "render/attractors.hpp"   // Vec3f

#include <array>
#include <vector>

namespace sonividens::render {

// Shared renderer for the geometry visuals: glowing lines and point sprites
// with additive blending, drawn over the line_art_backdrop shader. Visuals
// fill a vertex list plus draw batches each frame; this class uploads them
// and issues the draw calls with line_art.vert/.frag.

struct LineVertex {
    float x, y, z;
    float age;        // 0 = newest .. 1 = oldest (fades trails; ages sparks)
    float lead;       // palette slot (0..11)
    float size;       // point size in px at 1080p (points only)
    float intensity;  // brightness multiplier
};

enum class LineMode : int {
    Trail = 0,  // line strips faded by age, whitening toward the newest end
    Dust  = 1,  // short streaks (GL_LINES)
    Head  = 2,  // bright soft points
    Spark = 3,  // expanding ring + flash points
    Dot   = 4,  // small dust points
    Guide = 5,  // faint constant lines (construction lines, arms, ...)
    Seed  = 6,  // filled discs lit like beads, in the lead colour
};

struct LineBatch {
    unsigned primitive;  // GL_LINE_STRIP, GL_LINES or GL_POINTS
    LineMode mode;
    int      first;
    int      count;
};

struct LinePalette {
    float hue_base   = 0.655f;  // 0..1
    float hue_spread = 0.016f;  // hue step between consecutive leads
    float saturation = 1.0f;    // scale on the shader's saturation
    // Rainbow: hue runs once round the colour wheel with the angle around
    // LineArtFrame::hue_axis, instead of stepping per lead.
    bool  rainbow    = false;
};

// Column-major 3x3 (OpenGL layout): m[col * 3 + row].
using Mat3 = std::array<float, 9>;

// Rotation that puts `up_axis` on screen-up, spins `yaw` around it, then
// tilts it toward the viewer by `pitch`; scaled by `scale`.
Mat3 orbit_view(const Vec3f& up_axis, float yaw, float pitch, float scale);

// View for flat figures drawn in the world XY plane: face-on, then turned
// by `yaw` and tilted by `pitch` (mouse drag); scaled by `scale`.
Mat3 plane_view(float yaw, float pitch, float scale);

// Two unit vectors perpendicular to `axis` (and to each other), forming a
// right-handed basis (e1, axis, e3) -- the same one orbit_view uses.
void perpendicular_basis(const Vec3f& axis, Vec3f& e1, Vec3f& e3);

// HSV (all 0..1) -> RGB, for accents computed on the CPU.
std::array<float, 3> hsv_to_rgb(float h, float s, float v);

struct LineArtFrame {
    Mat3        view {};
    Vec3f       center {};
    LinePalette palette {};
    Vec3f       hue_axis {0.0f, 0.0f, 1.0f};   // world axis for the rainbow palette
    int         lead_count = 1;                 // number of palette slots in use
    std::array<float, 12> lead_energy {};      // per-slot brightness drive, 0..1
    float       hue_shift   = 0.0f;
    float       beat        = 0.0f;
    float       bass        = 0.0f;
    float       high        = 0.0f;
    bool        transparent = false;            // colour-keyed background
};

class LineArtRenderer {
public:
    // Takes an already-linked program built from line_art.vert/.frag.
    bool init(unsigned int program);
    bool ready() const { return program_ != 0; }

    void draw(const std::vector<LineVertex>& vertices,
              const std::vector<LineBatch>&  batches,
              const LineArtFrame&            frame,
              int width, int height);

private:
    unsigned int program_ = 0;
    unsigned int vao_     = 0;
    unsigned int vbo_     = 0;
};

} // namespace sonividens::render

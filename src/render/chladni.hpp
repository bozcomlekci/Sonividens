#pragma once

// Chladni figures: sand on a square plate that vibrates in one of its
// modes collects along the nodal lines, where the plate stands still. The
// displacement of mode (n, m) is the classic free-edge approximation
//   Z(x, y) = cos(n pi u) cos(m pi v) + s cos(m pi u) cos(n pi v),
// with u = (x + 1) / 2 and v = (y + 1) / 2 across the plate [-1, 1]^2 and
// s = +1 or -1. Each grain hops at random in proportion to how far the
// plate moves under it, and drifts down toward the nearest node, so the
// sand gathers on the nodal lines. A change of mode glides: the two
// displacements blend over a second or two, and the sand follows the lines
// as they move. Pure C++ (no GL), so it builds and tests on any platform.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace sonividens::render {

struct ChladniMode {
    int   n    = 3;
    int   m    = 2;
    float sign = -1.0f;  // +1: the symmetric pair of terms; -1: the antisymmetric one
};

class ChladniPlate {
public:
    static constexpr int   kMaxGrains = 24000;
    static constexpr int   kMaxOrder  = 9;               // highest n or m in modes()
    static constexpr float kMaxStep   = 1.0f / 120.0f;  // longest sand step, in seconds
    // How far a grain hops (scaled by the plate's motion under it and by
    // the shake), and how fast it drifts down to the nearest node.
    static constexpr float kHop   = 0.35f;
    static constexpr float kDrift = 0.25f;

    explicit ChladniPlate(int grains, std::uint32_t seed = 1u);

    // The modes the visual uses, from the lowest frequency (n^2 + m^2) up.
    // Modes with a many-armed star of nodal lines are left out: sand heaps
    // up in the star instead of drawing lines.
    static const std::vector<ChladniMode>& modes();
    // The displacement of `mode` at (x, y), in -2..2, with its gradient.
    static float displacement(const ChladniMode& mode, float x, float y, float& dx, float& dy);

    // Glides from the current displacement to modes()[index] over `seconds`.
    void  set_mode(int index, float seconds);
    int   mode() const { return to_; }
    // 0..1: how far the current glide has come (1 = settled on mode()).
    float glide() const { return glide_; }
    // The displacement the sand feels at (x, y), blended during a glide,
    // with its gradient.
    float field(float x, float y, float& dx, float& dy) const;

    // Advances the sand `seconds`. `shake` sets how hard the plate
    // vibrates (0 still, about 1 loud), and `floor` keeps even the grains
    // on a node hopping a little, so the lines keep some width.
    void advance(float seconds, float shake, float floor);

    // Resizes the sand; new grains land at random.
    void  set_grain_count(int count);
    int   grain_count() const { return static_cast<int>(x_.size()); }
    float x(int i) const { return x_[static_cast<std::size_t>(i)]; }
    float y(int i) const { return y_[static_cast<std::size_t>(i)]; }
    // Where grain i was before the last advance.
    float previous_x(int i) const { return px_[static_cast<std::size_t>(i)]; }
    float previous_y(int i) const { return py_[static_cast<std::size_t>(i)]; }
    // |Z| / 2 under grain i at its last step: 0 on a nodal line, 1 at the
    // strongest antinode.
    float motion(int i) const { return motion_[static_cast<std::size_t>(i)]; }
    // The mean of motion() over the sand: how far it is from settling.
    float unrest() const;

private:
    float uniform();  // -1..1

    std::vector<float> x_, y_, px_, py_, motion_;
    std::uint32_t      state_;
    int                from_  = 0;
    int                to_    = 0;
    float              glide_ = 1.0f;
    float              rate_  = 1.0f;  // glide progress per second
};

} // namespace sonividens::render

#pragma once

// Gray-Scott reaction-diffusion: two chemicals, A and B, on a grid. B feeds
// on A (A + 2B -> 3B), fresh A is fed in at rate f, and B is removed at
// rate f + k. One iteration of Karl Sims' discrete form is
//   A += Da lap(A) - A B^2 + f (1 - A)
//   B += Db lap(B) + A B^2 - (f + k) B
// with Da = 1, Db = 0.5 and a 3x3 Laplacian (centre -1, sides 0.2,
// corners 0.05). The edges are closed (no flux). Depending on f and k, B
// settles into spots, worms or coral. advect() adds a slow zoom and swirl,
// so the pattern keeps growing outward from the centre instead of freezing.
// Pure C++ (no GL), so it builds and tests on any platform.

#include <cstdint>
#include <vector>

namespace sonividens::render {

struct GrayScottRates {
    float feed;
    float kill;
};

// The feed and kill along the path the reaction-diffusion visual sweeps
// with the music: s = 0 gives spots, s = 0.65 worms and s = 1 coral (s is
// clamped to 0..1). Every point on the way keeps a living pattern.
GrayScottRates regime_rates(float s);

class GrayScott {
public:
    static constexpr float kDiffuseA = 1.0f;
    static constexpr float kDiffuseB = 0.5f;
    // f and k stay in this band. Below it the explicit step can blow up,
    // and above it B dies out.
    static constexpr float kMinFeed = 0.020f;
    static constexpr float kMaxFeed = 0.070f;
    static constexpr float kMinKill = 0.050f;
    static constexpr float kMaxKill = 0.070f;
    // B rarely exceeds this; to_bytes() maps 0..kDisplayMax onto 0..255.
    static constexpr float kDisplayMax = 0.45f;
    // B below this is set to zero.
    static constexpr float kFlush = 1e-12f;

    GrayScott(int width, int height);

    int width() const { return w_; }
    int height() const { return h_; }

    // All A, no B.
    void clear();
    void set_rates(float feed, float kill);
    float feed() const { return feed_; }
    float kill() const { return kill_; }

    // Runs the reaction and diffusion for `iterations` steps.
    void step(int iterations);
    // Moves the pattern: each cell takes the value from the point `zoom`
    // times closer to the centre, turned back by `turn` radians. With
    // zoom > 1 the pattern drifts outward; turn > 0 turns it
    // counter-clockwise. Bilinear; the centre stays put.
    void advect(float zoom, float turn);
    // Seeds B in a soft disc centred on (x, y), in cells.
    void drop(float x, float y, float radius);
    // Sets one cell (tests and debugging).
    void set(int x, int y, float a, float b);

    float a(int x, int y) const { return a_[index(x, y)]; }
    float b(int x, int y) const { return b_[index(x, y)]; }
    double mean_a() const;
    double mean_b() const;
    // Share of cells where B > threshold.
    double coverage(float threshold) const;

    // B scaled to bytes, row by row from y = 0: one texture's worth.
    void to_bytes(std::vector<std::uint8_t>& out) const;

private:
    // The grids carry a one-cell border, refreshed from the edge cells
    // before every iteration, so the Laplacian needs no bounds checks.
    int index(int x, int y) const { return (y + 1) * (w_ + 2) + (x + 1); }
    void fill_border(std::vector<float>& grid) const;
    float sample(const std::vector<float>& grid, float x, float y) const;

    int                w_;
    int                h_;
    float              feed_ = 0.04f;
    float              kill_ = 0.062f;
    std::vector<float> a_, b_;    // current state
    std::vector<float> na_, nb_;  // scratch for the next state
};

} // namespace sonividens::render

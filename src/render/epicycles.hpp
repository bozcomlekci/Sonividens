#pragma once

// Fourier epicycles: a chain of rotating circles, each centred on the rim
// of the one before. The last rim point (the pen) draws the closed curve
//   z(theta) = sum_k r_k * exp(i * (n_k * theta + phi_k)).
// Every frequency is n = 1 (mod m), which gives the curve m-fold rotational
// symmetry: z(theta + 2*pi/m) = exp(2*pi*i/m) * z(theta). The music sets the
// radii live. Pure C++ (no GL), so it builds and tests on any platform.

#include <complex>
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

namespace sonividens::render {

class EpicycleSystem {
public:
    using Complex = std::complex<float>;

    static constexpr int   kMaxCircles     = 48;    // per figure
    static constexpr int   kSamplesPerTurn = 2048;  // pen trail resolution
    static constexpr int   kTrailCapacity  = 2 * kSamplesPerTurn;
    static constexpr int   kCurveSamples   = 1024;
    static constexpr float kFadeRate       = 2.5f;  // circles grow / shrink at this rate (1/s)

    // Phases all zero give stars, alternating phases polygons, random
    // phases organic shapes.
    enum class Style { Star, Polygon, Organic };

    EpicycleSystem(int symmetry, int circles, std::uint32_t seed);

    // The k-th frequency of the m-fold family, smallest first:
    // 1, 1-m, 1+m, 1-2m, 1+2m, ...
    static int frequency(int symmetry, int k);

    // Starts a new figure. The old circles shrink away while the new ones
    // grow, so the pen never jumps.
    void new_figure(int symmetry, Style style);
    // Circles beyond `n` shrink away; missing ones grow in.
    void set_circle_count(int n);

    // Once per frame: drive[k] in 0..1 sets circle k's radius (e.g. from
    // the spectrum); fades progress by `wall_dt` seconds. Also refreshes
    // curve() and extent().
    void update(const float* drive, int n, float wall_dt);

    // Turns the fundamental by `turns` revolutions, recording the pen.
    void advance(float turns);

    int   symmetry() const { return symmetry_; }
    Style style() const { return style_; }
    int   circle_count() const { return count_; }

    // The chain at the current angle: joints[0] is the origin, joints[i+1]
    // is the rim point of circle i (centred on joints[i] with radii[i]);
    // the last joint is the pen. slots[i] is circle i's index within its
    // figure (the drive it follows). Circles too small to see are skipped.
    void chain(std::vector<Complex>& joints, std::vector<float>& radii, std::vector<int>& slots) const;

    Complex pen() const { return pen_at(theta_); }
    Complex pen_at(double theta) const;

    // The closed curve the current circles trace over one turn.
    const std::vector<Complex>& curve() const { return curve_; }
    // Sum of all radii: nothing drawn (curve, chain, circles) reaches
    // further from the origin.
    float extent() const { return extent_; }

    std::size_t trail_size() const { return trail_count_; }
    Complex     trail_point(std::size_t i) const;  // 0 = oldest

    double theta() const { return theta_; }

private:
    struct Circle {
        int   freq;
        int   slot;        // index within its figure (selects the drive)
        int   figure;      // generation it belongs to
        float base;        // radius at the nominal drive
        float phase;
        float drive  = 0.0f;  // smoothed 0..1
        float weight = 0.0f;  // fade 0..1
        float target = 0.0f;  // weight it is heading for
    };

    float radius(const Circle& c) const;
    void  refresh_curve();
    void  push_trail(const Complex& z);

    std::mt19937        rng_;
    std::vector<Circle> circles_;
    int                 symmetry_ = 5;
    Style               style_    = Style::Star;
    int                 count_    = 20;
    int                 figure_   = 0;

    double theta_       = 0.0;  // fundamental angle, kept in [0, 2*pi)
    double next_sample_ = 0.0;  // angle of the next trail sample

    std::vector<Complex> trail_;
    std::size_t          trail_head_  = 0;
    std::size_t          trail_count_ = 0;

    std::vector<Complex>              curve_;
    std::vector<std::complex<double>> curve_sum_;  // scratch for refresh_curve
    float                             extent_ = 1.0f;
};

} // namespace sonividens::render

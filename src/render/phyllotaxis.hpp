#pragma once

// Phyllotaxis: seeds packed like the florets of a sunflower. In Vogel's
// model seed k sits at radius sqrt(k) and angle k a. With the golden angle
// (a = 137.5 deg) the seeds pack evenly and line up in two families of
// spirals (parastichies) whose counts are neighbouring Fibonacci numbers.
// The other noble angles, 2 pi / (k + 1 / phi), pack just as evenly with
// other spiral counts: k = 3 gives 29 and 47 (Lucas numbers), and so on.
//
// Here the head grows: seeds are born at the centre, each turned by the
// divergence angle from the one before, and drift outward as the square
// root of their age. A new divergence angle reaches only the seeds born
// after it, so a new arrangement grows outward from the centre. A twist
// turns every seed by an angle proportional to its age, which detunes the
// divergence angle of the whole head at once. Pure C++ (no GL), so it
// builds and tests on any platform.

#include <array>
#include <cstddef>
#include <cstdint>

namespace sonividens::render {

class Phyllotaxis {
public:
    static constexpr int kMaxSeeds = 3000;
    static constexpr int kFamilies = 4;  // the noble angles with k = 2 .. 5

    // The divergence angle of `family` (0 .. kFamilies - 1), in radians:
    // 2 pi / (family + 2 + 1 / phi). Family 0 is the golden angle.
    static float divergence(int family);
    // The family's spiral counts: 1, k, k + 1, 2k + 1, ... (k = family + 2),
    // each the sum of the two before; `index` 0 is the first.
    static int spiral_count(int family, int index);
    // The family's spiral count nearest `count`.
    static int spirals_near(int family, float count);
    // Seeds `id` and `id + count` (for one of the family's spiral counts)
    // lie on the same spiral; this ranks the `count` spirals by angle, so
    // neighbouring spirals get neighbouring ranks (0 .. count - 1).
    static int spiral_rank(int family, int count, std::int64_t id);

    // Starts with `prefill` seeds already grown in the golden arrangement.
    explicit Phyllotaxis(int prefill = kMaxSeeds);

    // The divergence family for the seeds born from now on.
    void set_family(int family);
    int  family() const { return family_now_; }
    // Grows the head by `births` seeds (fractional: it grows smoothly).
    void grow(double births);

    // Seeds kept, newest first: rank 0 is the newest.
    int          count() const;
    std::int64_t id(int rank) const { return newest_ - rank; }
    // How many births ago the seed was born: its radius is sqrt(age).
    float        age(int rank) const;
    float        angle(int rank) const;     // its birth angle, radians
    int          family_of(int rank) const;  // the divergence family it was born with
    double       phase() const { return phase_; }

    // Where a seed of this age and birth angle sits, twisted by `twist`
    // radians per unit of age and turned by `spin`.
    static void position(float age, float angle, float twist, float spin, float& x, float& y);

private:
    static constexpr int kCapacity = 4096;  // more than kMaxSeeds
    static std::size_t slot(std::int64_t id) { return static_cast<std::size_t>(id % kCapacity); }

    std::array<float, kCapacity>        angle_ {};
    std::array<std::uint8_t, kCapacity> family_ {};
    double       phase_      = 0.0;  // births so far: seed `id` is born when the phase reaches id
    std::int64_t newest_     = -1;
    double       next_angle_ = 0.0;   // the next seed's birth angle, within one turn
    int          family_now_ = 0;
};

} // namespace sonividens::render

#pragma once

// The spectrum's recent history, behind spectrum_ridgeline: a ring of rows,
// each one moment's spectrum drawn as a ridge. A row mirrors the spectrum
// about its middle, bass in the centre and highs toward both ends, inside a
// central band, and the margins stay flat. Fine noise breaks the ridge into
// jagged peaks, like a mountain range whose outline follows the spectrum.
// Heights are bytes, one texture row per moment. Pure C++ (no GL), so it
// builds and tests on any platform.

#include <cstdint>
#include <random>
#include <vector>

namespace sonividens::render {

class SpectrumHistory {
public:
    static constexpr int   kColumns    = 256;
    static constexpr int   kRows       = 128;    // the most rows the visual can show
    static constexpr float kRidgeWidth = 0.72f;  // share of a row the ridge spans
    static constexpr int   kNoiseKnots = 4;      // columns between noise knots
    // Bin values are raised to this power, which lifts quiet bins without
    // flattening loud ones.
    static constexpr float kCompress = 0.55f;
    // The bins spread over the ridge as r^kSpread: above 1 gives the low
    // bins, where most of the music is, more width.
    static constexpr float kSpread = 1.3f;
    // How deeply the noise cuts into the ridge, at no jitter and at full,
    // and the noise left in the flat margins, as shares of the full height.
    static constexpr float kMinCut      = 0.30f;
    static constexpr float kMaxCut      = 0.80f;
    static constexpr float kMarginNoise = 0.008f;

    explicit SpectrumHistory(unsigned seed = 1u);

    // Builds a row from `bins` (`count` log-frequency bars, low to high,
    // each 0..1) and makes it the newest. `jitter` (0..1) sets how deeply
    // the noise cuts into the ridge.
    void push(const float* bins, int count, float jitter);
    // Flattens every row, leaving only the margins' faint noise.
    void clear();

    // The ring slot (texture row) of the row pushed `age` pushes ago
    // (0 = the newest).
    int slot(int age) const;
    const std::uint8_t* row(int age) const;
    // Every slot, kRows rows of kColumns bytes: the whole texture.
    const std::uint8_t* data() const { return rows_.data(); }
    std::uint64_t pushed() const { return pushed_; }

    // The noiseless ridge height (0..1) at `column` for these bins: the
    // bins mirrored about the middle, joined by a Catmull-Rom spline that
    // never overshoots them, and compressed, under an envelope that falls
    // to zero at the ridge's ends.
    // The low bins get more width than the high ones.
    static float profile(const float* bins, int count, int column);
    // The bin (fractional) shown at ridge position r (see ridge_position).
    static float bin_at(float r, int count);
    // How far `column` sits from the middle: 0 at the centre, 1 at the
    // ridge's ends, beyond 1 in the margins.
    static float ridge_position(int column);

private:
    std::vector<std::uint8_t> rows_;
    std::vector<float>        knots_;  // scratch: this row's noise
    std::mt19937              rng_;
    int                       head_   = 0;  // slot of the newest row
    std::uint64_t             pushed_ = 0;
};

} // namespace sonividens::render

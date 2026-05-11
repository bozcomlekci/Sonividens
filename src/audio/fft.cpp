// src/audio/fft.cpp
#include "audio/fft.hpp"

#include <cassert>
#include <cmath>
#include <cstdint>
#include <numbers>

namespace sonividens::audio {

FFT::FFT(std::size_t size) : size_(size) {
    // Require power of two.
    assert(size > 0 && (size & (size - 1)) == 0);

    twiddle_cos_.resize(size_ / 2);
    twiddle_sin_.resize(size_ / 2);
    for (std::size_t k = 0; k < size_ / 2; ++k) {
        const double theta = -2.0 * std::numbers::pi * static_cast<double>(k)
                                  / static_cast<double>(size_);
        twiddle_cos_[k] = static_cast<float>(std::cos(theta));
        twiddle_sin_[k] = static_cast<float>(std::sin(theta));
    }

    bit_reverse_.resize(size_);
    const unsigned log2n = [&]{
        unsigned n = 0;
        while ((1u << n) < size_) ++n;
        return n;
    }();
    for (unsigned i = 0; i < size_; ++i) {
        unsigned r = 0;
        for (unsigned b = 0; b < log2n; ++b)
            if (i & (1u << b)) r |= 1u << (log2n - 1 - b);
        bit_reverse_[i] = r;
    }

    real_.resize(size_);
    imag_.resize(size_);
}

void FFT::forward_real(std::span<const float> input,
                       std::span<float>        magnitudes) {
    assert(input.size() == size_);
    assert(magnitudes.size() == size_ / 2 + 1);

    // Bit-reversed copy of real input into real_; imag_ starts at zero.
    for (std::size_t i = 0; i < size_; ++i) {
        real_[bit_reverse_[i]] = input[i];
        imag_[i] = 0.0f;
    }

    // Iterative butterflies. m doubles each stage.
    for (std::size_t m = 2; m <= size_; m <<= 1) {
        const std::size_t half = m / 2;
        const std::size_t step = size_ / m;
        for (std::size_t k = 0; k < size_; k += m) {
            for (std::size_t j = 0; j < half; ++j) {
                const std::size_t tw = j * step;
                const float wr = twiddle_cos_[tw];
                const float wi = twiddle_sin_[tw];
                const float tr = wr * real_[k + j + half] - wi * imag_[k + j + half];
                const float ti = wr * imag_[k + j + half] + wi * real_[k + j + half];
                real_[k + j + half] = real_[k + j] - tr;
                imag_[k + j + half] = imag_[k + j] - ti;
                real_[k + j]        = real_[k + j] + tr;
                imag_[k + j]        = imag_[k + j] + ti;
            }
        }
    }

    // Magnitudes for bins 0..N/2 inclusive.
    for (std::size_t i = 0; i < size_ / 2 + 1; ++i) {
        magnitudes[i] = std::sqrt(real_[i] * real_[i] + imag_[i] * imag_[i]);
    }
}

bool FFT::self_test() {
    constexpr std::size_t   N           = 1024;
    constexpr std::uint32_t sample_rate = 48000;
    constexpr float         test_freq   = 1000.0f;
    const float bin_hz = static_cast<float>(sample_rate) / static_cast<float>(N);
    const std::size_t expected_bin =
        static_cast<std::size_t>(std::round(test_freq / bin_hz)); // 21

    std::vector<float> input(N);
    for (std::size_t i = 0; i < N; ++i) {
        input[i] = std::sin(2.0f * static_cast<float>(std::numbers::pi)
                                 * test_freq
                                 * static_cast<float>(i)
                                 / static_cast<float>(sample_rate));
    }

    FFT fft(N);
    std::vector<float> mag(N / 2 + 1);
    fft.forward_real(input, mag);

    std::size_t peak = 0;
    for (std::size_t i = 1; i < mag.size(); ++i) {
        if (mag[i] > mag[peak]) peak = i;
    }

    return peak >= expected_bin - 1 && peak <= expected_bin + 1;
}

} // namespace sonividens::audio

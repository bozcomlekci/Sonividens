// src/audio/fft.hpp
#pragma once

#include <cstddef>
#include <span>
#include <vector>

namespace sonividens::audio {

class FFT {
public:
    explicit FFT(std::size_t size);
    // Output length is size/2 + 1 (DC through Nyquist inclusive).
    void forward_real(std::span<const float> input,
                      std::span<float>        magnitudes);
    static bool self_test();
private:
    std::size_t           size_;
    std::vector<float>    twiddle_cos_, twiddle_sin_;
    std::vector<float>    real_, imag_;
    std::vector<unsigned> bit_reverse_;
};

} // namespace sonividens::audio

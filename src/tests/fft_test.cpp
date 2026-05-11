// src/tests/fft_test.cpp
#include "audio/fft.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>

int main() {
    if (!sonividens::audio::FFT::self_test()) {
        std::fprintf(stderr, "FFT self-test failed\n");
        return EXIT_FAILURE;
    }
    std::printf("FFT self-test: OK\n");
    return EXIT_SUCCESS;
}

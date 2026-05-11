#include "app.hpp"

#ifdef _WIN32
#include <windows.h>
// Force high-performance GPU usage on laptops with dual GPUs
extern "C" {
    _declspec(dllexport) DWORD NvOptimusEnablement = 1;
    _declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}
#endif

int main() {
    sonividens::App app;
    return app.run();
}

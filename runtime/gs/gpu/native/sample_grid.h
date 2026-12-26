// The super-sampling the native passes take, and where its samples lie (shaders/sample_grid.glsl).
#pragma once
#include <cstdint>

// 1, 4 or 16 samples on a square grid, or 32 on every other place of an 8 x 8 grid; given as the renderer has them, as
// powers of two across and down.
constexpr bool nativeSampleGrid(std::uint32_t x_log2,std::uint32_t y_log2) {
    return (x_log2==y_log2 && x_log2<=2) || (x_log2==2 && y_log2==3);
}
// How far a pixel's last sample lies from its first, across and down, in 1/16 pixels.
constexpr int nativeSampleReach(std::uint32_t y_log2) {return 16-(16>>y_log2);}

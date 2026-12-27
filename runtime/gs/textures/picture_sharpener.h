// Four times the size for a drawn picture of the game that the texture pack has no file for (the story's speaking portraits
// of some forms), so that it is not shown pixel by pixel beside the pack's art. No new detail is made up: the picture is
// enlarged, smoothed along its lines and not across them, and its soft edges drawn together.
#pragma once
#include <cstdint>
#include <vector>

namespace picture_sharpener {
inline constexpr unsigned factor=4;
enum class Edges {Narrow,Soft}; // Soft: left as wide as they are, for light, whose edges are part of it.
// `pixels`: RGBA8, alpha 255 opaque, rows from the top. The result is `factor` times as wide and high. About a fifth of a
// second for 128 x 256: not for the game's thread.
std::vector<std::uint32_t> sharpen(const std::vector<std::uint32_t>& pixels,unsigned width,unsigned height,Edges edges=Edges::Narrow);
}

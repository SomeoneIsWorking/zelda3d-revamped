// Images at another size or laid over another shape. Alpha is multiplied into colour for the
// filtering and taken out again, so a clear pixel's colour does not spread; the `Apart` forms
// filter every channel on its own, for an image that has it multiplied in or whose alpha is not
// coverage.
#pragma once

#include "imaging/image.hpp"

#include <array>
#include <span>

namespace z3d::setup {

enum class Filter { Nearest, Box, Bilinear, Bicubic, Lanczos };

[[nodiscard]] Image resize(const Image &image, Size size, Filter filter);
[[nodiscard]] Image resizeApart(const Image &image, Size size, Filter filter);

// Each `factor` pixels square to their mean.
[[nodiscard]] Image reduce(const Image &image, int factor);

// Made smaller to fit `limit`, its shape kept; an image that fits stays as it is.
[[nodiscard]] Image thumbnail(const Image &image, Size limit, Filter filter);

// A target box and where its corners come from: x, y of the top left, bottom left, bottom right and
// top right.
struct MeshCell {
  Box target;
  std::array<double, 8> quad{};
};
// An image of the same size drawn from the cells with bicubic sampling, each channel on its own;
// what no cell covers, or comes from outside the image, is 0.
[[nodiscard]] Image meshApart(const Image &image, std::span<const MeshCell> cells);

// Turned clockwise by quarter turns.
[[nodiscard]] Image turned(const Image &image, int quarters);
[[nodiscard]] Image upsideDown(const Image &image);

} // namespace z3d::setup

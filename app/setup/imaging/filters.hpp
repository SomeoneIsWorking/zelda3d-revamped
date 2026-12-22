// Neighbourhood filters.
#pragma once

#include "imaging/image.hpp"

namespace z3d::setup {

// The most and the least of the `side` pixels square around each; `side` is odd. One channel.
[[nodiscard]] Image maxFilter(const Image &image, int side);
[[nodiscard]] Image minFilter(const Image &image, int side);

// Three box blurs that come to a Gaussian of `radius`.
[[nodiscard]] Image gaussianBlur(const Image &image, float radius);

} // namespace z3d::setup

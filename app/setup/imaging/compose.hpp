// Images cut, laid over each other and mixed.
#pragma once

#include "imaging/image.hpp"

#include <array>
#include <cstdint>

namespace z3d::setup {

// A colour of an image's channels in order; one for a mask or grey, the rest unread.
using Colour = std::array<uint8_t, 4>;

struct Place {
  int x = 0;
  int y = 0;
};

[[nodiscard]] Image filled(Size size, int channels, Colour colour);

// `box` of the image; 0 where it is outside.
[[nodiscard]] Image crop(const Image &image, Box box);

// `piece` in place of what `image` has there, cut at the image's edges.
void paste(Image &image, const Image &piece, Place at);
// The same mixed in by `mask`, one channel of the piece's size.
void paste(Image &image, const Image &piece, Place at, const Image &mask);
void fill(Image &image, Box box, Colour colour);

// `piece` laid over `image`, both RGBA, by its alpha.
void lay(Image &image, const Image &piece, Place at = {});

// `over` where `mask` (one channel) is full, `under` where it is 0, mixed between.
[[nodiscard]] Image composite(const Image &over, const Image &under, const Image &mask);
// From `a` at a share of 0 to `b` at 1.
[[nodiscard]] Image blend(const Image &a, const Image &b, double share);

} // namespace z3d::setup

// Work on an image's channels, pixel by pixel.
#pragma once

#include "imaging/image.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <vector>

namespace z3d::setup {

[[nodiscard]] Image channel(const Image &image, int index);
// The last channel of an image with alpha.
[[nodiscard]] Image alphaOf(const Image &image);
// One image of single channels, all of one size.
[[nodiscard]] Image merged(std::initializer_list<const Image *> channels);
// `image` with `alpha` (one channel) in place of its own; RGB becomes RGBA.
[[nodiscard]] Image withAlpha(const Image &image, const Image &alpha);

// Luma (ITU-R 601), alpha left out.
[[nodiscard]] Image toGrey(const Image &image);
// Alpha dropped, grey repeated.
[[nodiscard]] Image toRgb(const Image &image);
// Alpha full where the image has none, grey repeated.
[[nodiscard]] Image toRgba(const Image &image);
// Hue, saturation and value, of 0 to 255 each.
[[nodiscard]] Image toHsv(const Image &image);
// RGBA with alpha multiplied into colour, and taken out again.
[[nodiscard]] Image premultiplied(const Image &image);
[[nodiscard]] Image unmultiplied(const Image &image);

// Two images of one size and channels, value by value.
[[nodiscard]] Image multiply(const Image &a, const Image &b);
[[nodiscard]] Image subtract(const Image &a, const Image &b);
[[nodiscard]] Image difference(const Image &a, const Image &b);
[[nodiscard]] Image lighter(const Image &a, const Image &b);
[[nodiscard]] Image inverted(const Image &image);

// Every value of every channel through `change`, its results rounded half to even and held to 0 to
// 255.
template <typename Change> [[nodiscard]] Image mapped(Image image, const Change &change) {
  std::array<uint8_t, 256> table{};
  for (int value = 0; value < 256; ++value) {
    table[static_cast<size_t>(value)] = static_cast<uint8_t>(
        std::clamp(std::nearbyint(static_cast<double>(change(value))), 0.0, 255.0));
  }
  for (uint8_t &value : image.pixels) {
    value = table[value];
  }
  return image;
}

// Moved by whole pixels, what leaves one side coming in at the other.
[[nodiscard]] Image offset(const Image &image, int dx, int dy);

// The least box around the pixels that are not 0 (of an image with alpha, not clear).
[[nodiscard]] std::optional<Box> inkBox(const Image &image);

// Each channel's mean.
[[nodiscard]] std::vector<double> means(const Image &image);

} // namespace z3d::setup

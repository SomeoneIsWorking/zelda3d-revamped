#include "imaging/filters.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace z3d::setup {
namespace {

void requireOneChannel(const Image &image) {
  if (image.channels != 1) {
    throw std::invalid_argument("a filter of one channel on an image of more");
  }
}

Image transposed(const Image &image) {
  Image out({image.size.height, image.size.width}, 1);
  for (int y = 0; y < image.size.height; ++y) {
    for (int x = 0; x < image.size.width; ++x) {
      *out.at(y, x) = *image.at(x, y);
    }
  }
  return out;
}

// Each row's value at x picked from those `reach` around it.
template <typename Pick> Image rowsPicked(const Image &image, int reach, const Pick &pick) {
  Image out = image;
  const int width = image.size.width;
  for (int y = 0; y < image.size.height; ++y) {
    const uint8_t *row = image.at(0, y);
    for (int x = 0; x < width; ++x) {
      *out.at(x, y) = *pick(row + std::max(x - reach, 0), row + std::min(x + reach + 1, width));
    }
  }
  return out;
}

template <typename Pick> Image picked(const Image &image, int side, const Pick &pick) {
  requireOneChannel(image);
  if (side < 1 || side % 2 == 0) {
    throw std::invalid_argument("a filter with an even side");
  }
  return transposed(rowsPicked(transposed(rowsPicked(image, side / 2, pick)), side / 2, pick));
}

// Each row averaged over `radius` pixels both ways, a part of the pixel past them counted by its
// share, the row's ends repeated outwards. In fixed point of 24 bits.
Image rowsBlurred(const Image &image, float radius) {
  const int whole = static_cast<int>(radius);
  const auto weight = static_cast<uint32_t>(static_cast<float>(1U << 24U) / (radius * 2 + 1));
  const uint32_t edge = ((1U << 24U) - static_cast<uint32_t>(whole * 2 + 1) * weight) / 2;
  Image out = image;
  const int last = image.size.width - 1;
  for (int y = 0; y < image.size.height; ++y) {
    const uint8_t *row = image.at(0, y);
    const auto value = [&](int x) {
      return uint32_t{row[std::clamp(x, 0, last)]};
    };
    uint32_t sum = 0;
    for (int x = -whole - 1; x < whole; ++x) {
      sum += value(x);
    }
    for (int x = 0; x <= last; ++x) {
      sum += value(x + whole) - value(x - whole - 1);
      const uint32_t mean = sum * weight + (value(x - whole - 1) + value(x + whole + 1)) * edge;
      *out.at(x, y) = static_cast<uint8_t>((mean + (1U << 23U)) >> 24U);
    }
  }
  return out;
}

} // namespace

Image maxFilter(const Image &image, int side) {
  return picked(image, side, [](const uint8_t *first, const uint8_t *end) {
    return std::max_element(first, end);
  });
}

Image minFilter(const Image &image, int side) {
  return picked(image, side, [](const uint8_t *first, const uint8_t *end) {
    return std::min_element(first, end);
  });
}

Image gaussianBlur(const Image &image, float radius) {
  requireOneChannel(image);
  constexpr int kPasses = 3;
  // The box whose passes have the Gaussian's variance (Gwosdek and others, "Theoretical Foundations
  // of Gaussian Convolution by Extended Box Filtering"), a whole radius and a fraction.
  const float variance = radius * radius / kPasses;
  const auto length = static_cast<float>(std::sqrt(12.0 * variance + 1.0));
  const auto whole = static_cast<float>(std::floor((length - 1.0) / 2.0));
  float fraction = (2 * whole + 1) * (whole * (whole + 1) - 3 * variance);
  fraction /= 6 * (variance - (whole + 1) * (whole + 1));
  const float box = whole + fraction;
  if (box == 0 || image.pixels.empty()) {
    return image;
  }
  Image out = image;
  for (int turn = 0; turn < 2; ++turn) {
    for (int pass = 0; pass < kPasses; ++pass) {
      out = rowsBlurred(out, box);
    }
    out = transposed(out);
  }
  return out;
}

} // namespace z3d::setup

#include "imaging/compose.hpp"

#include "imaging/arithmetic.hpp"

#include <algorithm>
#include <stdexcept>

namespace z3d::setup {
namespace {

// The part of `box` inside `size`.
Box inside(Box box, Size size) {
  return {std::max(box.left, 0), std::max(box.top, 0), std::min(box.right, size.width),
          std::min(box.bottom, size.height)};
}

Box placed(const Image &piece, Place at) {
  return {at.x, at.y, at.x + piece.size.width, at.y + piece.size.height};
}

void requireSame(bool same) {
  if (!same) {
    throw std::invalid_argument("images of different sizes or channels");
  }
}

} // namespace

Image filled(Size size, int channels, Colour colour) {
  Image out(size, channels);
  fill(out, {0, 0, size.width, size.height}, colour);
  return out;
}

Image crop(const Image &image, Box box) {
  Image out({std::max(box.right - box.left, 0), std::max(box.bottom - box.top, 0)}, image.channels);
  const Box from = inside(box, image.size);
  for (int y = from.top; from.left < from.right && y < from.bottom; ++y) {
    std::copy_n(image.at(from.left, y), (from.right - from.left) * image.channels,
                out.at(from.left - box.left, y - box.top));
  }
  return out;
}

void paste(Image &image, const Image &piece, Place at) {
  requireSame(image.channels == piece.channels);
  const Box to = inside(placed(piece, at), image.size);
  for (int y = to.top; to.left < to.right && y < to.bottom; ++y) {
    std::copy_n(piece.at(to.left - at.x, y - at.y), (to.right - to.left) * image.channels,
                image.at(to.left, y));
  }
}

void paste(Image &image, const Image &piece, Place at, const Image &mask) {
  requireSame(image.channels == piece.channels && mask.channels == 1 && mask.size == piece.size);
  const Box to = inside(placed(piece, at), image.size);
  for (int y = to.top; y < to.bottom; ++y) {
    for (int x = to.left; x < to.right; ++x) {
      const uint8_t share = *mask.at(x - at.x, y - at.y);
      const uint8_t *from = piece.at(x - at.x, y - at.y);
      uint8_t *pixel = image.at(x, y);
      for (int index = 0; index < image.channels; ++index) {
        pixel[index] = mixed(share, pixel[index], from[index]);
      }
    }
  }
}

void fill(Image &image, Box box, Colour colour) {
  const Box to = inside(box, image.size);
  for (int y = to.top; y < to.bottom; ++y) {
    for (int x = to.left; x < to.right; ++x) {
      std::copy_n(colour.begin(), image.channels, image.at(x, y));
    }
  }
}

void lay(Image &image, const Image &piece, Place at) {
  requireSame(image.channels == 4 && piece.channels == 4);
  const Box to = inside(placed(piece, at), image.size);
  for (int y = to.top; y < to.bottom; ++y) {
    for (int x = to.left; x < to.right; ++x) {
      const uint8_t *over = piece.at(x - at.x, y - at.y);
      uint8_t *under = image.at(x, y);
      if (over[3] == 0) {
        continue;
      }
      constexpr uint32_t kBits = 7;
      const uint32_t alpha = over[3] * 255U + under[3] * (255U - over[3]);
      const uint32_t share = over[3] * 255U * 255U * (1U << kBits) / alpha;
      const uint32_t rest = 255U * (1U << kBits) - share;
      for (int index = 0; index < 3; ++index) {
        under[index] = static_cast<uint8_t>(
            over255(over[index] * share + under[index] * rest + (0x80U << kBits)) >> kBits);
      }
      under[3] = static_cast<uint8_t>(over255(alpha + 0x80));
    }
  }
}

Image composite(const Image &over, const Image &under, const Image &mask) {
  requireSame(over.size == under.size && mask.size == under.size);
  Image out = under;
  paste(out, over, {}, mask);
  return out;
}

Image blend(const Image &a, const Image &b, double share) {
  requireSame(a.size == b.size && a.channels == b.channels);
  const auto part = static_cast<float>(share);
  Image out = a;
  for (size_t at = 0; at < out.pixels.size(); ++at) {
    const float value = static_cast<float>(int{a.pixels[at]}) +
                        part * static_cast<float>(b.pixels[at] - a.pixels[at]);
    out.pixels[at] = static_cast<uint8_t>(std::clamp(value, 0.0F, 255.0F));
  }
  return out;
}

} // namespace z3d::setup

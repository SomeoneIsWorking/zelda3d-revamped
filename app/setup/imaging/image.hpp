// An image in memory and what the sets' art is made with. Each operation gives the pixels Pillow
// gives for the same call: the art was drawn with it, and the checks compare pixel for pixel.
#pragma once

#include "base/bytes.hpp"

#include <cstdint>
#include <vector>

namespace z3d::setup {

struct Size {
  int width = 0;
  int height = 0;
  bool operator==(const Size &) const = default;
};

struct Place {
  int x = 0;
  int y = 0;
};

// Left and top inside, right and bottom outside.
struct Box {
  int left = 0;
  int top = 0;
  int right = 0;
  int bottom = 0;
  [[nodiscard]] Size size() const {
    return {right - left, bottom - top};
  }
  bool operator==(const Box &) const = default;
};

// 8 bits a channel, rows from the top: 1 channel (a mask or grey), 2 (grey and alpha), 3 (RGB) or 4
// (RGBA, alpha not multiplied in unless said).
struct Image {
  Size size;
  int channels = 4;
  std::vector<uint8_t> pixels;

  Image() = default;
  Image(Size size, int channels, uint8_t value = 0)
      : size(size), channels(channels),
        pixels(static_cast<size_t>(size.width) * static_cast<size_t>(size.height) *
                   static_cast<size_t>(channels),
               value) {
  }
  [[nodiscard]] uint8_t *at(int x, int y) {
    return pixels.data() + offset(x, y);
  }
  [[nodiscard]] const uint8_t *at(int x, int y) const {
    return pixels.data() + offset(x, y);
  }

private:
  [[nodiscard]] size_t offset(int x, int y) const {
    return (static_cast<size_t>(y) * static_cast<size_t>(size.width) + static_cast<size_t>(x)) *
           static_cast<size_t>(channels);
  }
};

} // namespace z3d::setup

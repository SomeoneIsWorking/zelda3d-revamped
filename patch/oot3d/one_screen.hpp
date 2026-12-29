// The game on one screen: its touch screen's pages drawn over the top screen's picture
// (one_screen.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// Where a touch page's pixel (0, 0) goes on the top screen, and its scale.
struct PagePlace {
  float left;
  float top;
  float scale;

  [[nodiscard]] constexpr float pageX(float topX) const {
    return (topX - left) / scale;
  }
  [[nodiscard]] constexpr float pageY(float topY) const {
    return (topY - top) / scale;
  }
};

} // namespace z3dmods::oot3d

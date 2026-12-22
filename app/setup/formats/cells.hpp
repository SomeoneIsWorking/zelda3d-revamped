// Cells of glyph textures: `part` of `from` laid at (x, y) of `onto`, as far as both reach.
#pragma once

#include "imaging/image.hpp"

#include <algorithm>
#include <stdexcept>

namespace z3d::setup {

inline void layCell(Image &onto, int x, int y, const Image &from, Box part) {
  if (onto.channels != from.channels) {
    throw std::invalid_argument("a cell of other channels than its texture");
  }
  const int width =
      std::min({part.right, from.size.width, part.left + onto.size.width - x}) - part.left;
  const int height =
      std::min({part.bottom, from.size.height, part.top + onto.size.height - y}) - part.top;
  if (width <= 0) {
    return;
  }
  for (int row = 0; row < height; ++row) {
    const uint8_t *const start = from.at(part.left, part.top + row);
    std::copy_n(start, width * from.channels, onto.at(x, y + row));
  }
}

} // namespace z3d::setup

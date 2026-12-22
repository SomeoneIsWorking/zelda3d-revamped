// A glyph drawn anew for a game's font.
#pragma once

#include "imaging/image.hpp"

#include <cstdint>
#include <map>

namespace z3d::setup {

struct DrawnGlyph {
  // Where the advance box starts in the cell, and its width.
  int left = 0;
  int advance = 0;
  // Of the font's cell size and channels.
  Image cell;
};

// By character code.
using DrawnGlyphs = std::map<uint32_t, DrawnGlyph>;

} // namespace z3d::setup

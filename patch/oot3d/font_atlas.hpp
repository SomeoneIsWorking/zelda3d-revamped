// The text font as one fixed texture, the game's static glyph texture (font_atlas.cpp): where a
// character is in it and how wide it is.
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// A character of a QbfFont as drawn from the static glyph texture: its cell there, sixteen a row,
// where its advance box starts in the cell and its advance, in the cell's pixels.
struct FontGlyph {
  uint32_t cell;
  uint32_t left;
  uint32_t advance;
};

// `character` in `font` (a QbfFont); the font's default character for one it lacks.
FontGlyph fontGlyph(const void *font, uint32_t character);

} // namespace z3dmods::oot3d

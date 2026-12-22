// GZFX, MM3D's text font (decomp/mm3d docs/formats/gzf.md): a sorted glyph table and sheets of
// 4-bit alpha that the game hands to the GPU whole, so a texture pack can replace them.
#pragma once

#include "base/bytes.hpp"
#include "formats/drawn_glyph.hpp"
#include "imaging/image.hpp"

#include <cstdint>
#include <vector>

namespace z3d::setup::gzf {

struct Glyph {
  uint32_t code = 0;
  uint16_t advance = 0;
  uint16_t sheet = 0;
  // Where the advance box starts in the cell.
  uint16_t left = 0;
  uint8_t column = 0;
  uint8_t row = 0;
};

struct Font {
  // The file up to the first sheet, whose glyph table build() writes again.
  Bytes head;
  Size cellSize;
  std::vector<Glyph> glyphs;
  // Each sheet's alpha, 1 channel of sixteen levels.
  std::vector<Image> sheets;

  static Font parse(View data);
  [[nodiscard]] Bytes build() const;
  // Each sheet as the game holds it: what Azahar's hash of a texture's bytes reads.
  [[nodiscard]] std::vector<Bytes> sheetBytes() const;
  // A glyph's cell in its sheet, or in a copy `scale` times larger.
  [[nodiscard]] Box box(const Glyph &glyph, int scale = 1) const;
  [[nodiscard]] Image cell(const Glyph &glyph) const;
  // The font with the glyphs of `drawn` in place of its own.
  [[nodiscard]] Font redrawn(const DrawnGlyphs &drawn) const;
};

} // namespace z3d::setup::gzf

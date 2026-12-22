// QBF1, OoT3D's text font (decomp/oot3d docs/message.md, "The font files"): a sorted glyph table
// and cells of 4-bit alpha, row by row with the high nibble first, or (message/sys8.qbf, the
// outlined digits of file select) of a byte a pixel, its intensity in the high nibble and its alpha
// in the low one. Also the texture the game keeps a font in once our patch makes every text
// renderer use its static glyph texture ("Drawing glyphs" there; patch/oot3d/font_atlas.cpp fills
// the same cells).
#pragma once

#include "base/bytes.hpp"
#include "formats/drawn_glyph.hpp"
#include "imaging/image.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace z3d::setup::qbf {

// The static glyph texture: characters 0 to 255 by code, sixteen a row.
inline constexpr int kColumns = 16;
inline constexpr int kChars = 256;

struct Glyph {
  uint16_t code = 0;
  uint16_t cell = 0;
  // Where the advance box starts in the cell, and its width.
  uint8_t left = 0;
  uint8_t advance = 0;
  uint16_t rest = 0;
};

struct Font {
  uint16_t defaultChar = 0;
  uint16_t unknown = 0;
  Size cell;
  uint8_t format = 0;
  // 4 or 8 a pixel.
  int bits = 4;
  std::vector<Glyph> glyphs;
  // Each of sixteen levels (0, 17, ... 255): 1 channel, or for 8 bits 2, intensity and alpha.
  std::vector<Image> cells;

  static Font parse(View data);
  // The file; only a font of 4 bits is written.
  [[nodiscard]] Bytes build() const;
  // The font with the glyphs of `drawn` in place of its own.
  [[nodiscard]] Font redrawn(const DrawnGlyphs &drawn) const;
  // The font's cell in each cell of the static glyph texture; none where the game's lookup fails
  // twice and the texture's cell stays empty.
  [[nodiscard]] std::array<std::optional<size_t>, kChars> textureCells() const;
};

// The static glyph texture, with the cells' channels.
[[nodiscard]] Image staticTexture(const Font &font);
// The same with `cells`, a larger copy of each of the font's, in place of its own.
[[nodiscard]] Image staticTexture(const Font &font, const std::vector<Image> &cells);

} // namespace z3d::setup::qbf

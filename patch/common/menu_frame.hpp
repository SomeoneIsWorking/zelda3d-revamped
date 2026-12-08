// What both games' single-screen menus draw alike from the shared menu atlas
// (tools/z3dmods/menu_atlas.py): where each of the eleven slots sits in the atlas's slot bar, and a
// number as the atlas's digits. The atlas header is each game's own (its namespace's AtlasPiece
// and kMenu* constants), so these take its values.
#pragma once

#include <stddef.h>
#include <stdint.h>

namespace z3dmods {

// The slot bar's first row's slots; the rest follow its badge in the second row.
inline constexpr uint32_t kMenuSlotsFirstRow = 7;

struct MenuSlotPlace {
  float left;
  float top;
};

// A slot's cell in the slot bar with its top left at (x, y): `pitch` apart in a row, the second
// row `rowPitch` lower and `badge` in.
constexpr MenuSlotPlace menuSlotPlace(float x, float y, uint32_t slot, float pitch, float rowPitch,
                                      float badge) {
  const uint32_t row = slot < kMenuSlotsFirstRow ? 0 : 1;
  const uint32_t column = row == 0 ? slot : slot - kMenuSlotsFirstRow;
  return {x + (row == 0 ? 0.0F : badge) + pitch * static_cast<float>(column),
          y + rowPitch * static_cast<float>(row)};
}

// A number's digits up to three, most significant first, from the atlas's ten; how many.
// Constant divisors: the CPU has no divide.
template <typename Piece>
size_t menuNumberGlyphs(uint32_t value, const Piece (&digits)[10], const Piece **glyphs) {
  size_t count = 0;
  if (value >= 100) {
    glyphs[count++] = &digits[value / 100 % 10];
  }
  if (value >= 10) {
    glyphs[count++] = &digits[value / 10 % 10];
  }
  glyphs[count++] = &digits[value % 10];
  return count;
}

} // namespace z3dmods

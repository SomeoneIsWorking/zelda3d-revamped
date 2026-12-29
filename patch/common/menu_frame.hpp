// What both games' single-screen menus draw alike from the shared menu atlas
// (tools/z3dmods/menu_atlas.py): the frame around every tab, where each of the eleven slots sits in
// the atlas's slot bar, and a number as the atlas's digits. The atlas header is each game's own
// (its namespace's AtlasPiece and kMenu* constants), so these take its values.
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

// The slots the menus show with the keyboard: its keys 1 to 8 (app/src/pad_input.cpp kSlotKeys).
inline constexpr uint32_t kMenuKeyboardSlots = 8;

// A keyboard slot's cell with the first's top left at (x, y): in one row, or in two where that
// would pass `right`, the panel's edge (Songs).
constexpr MenuSlotPlace menuKeyboardSlotPlace(float x, float y, uint32_t slot, float pitch,
                                              float rowPitch, float right) {
  const bool fits = x + pitch * static_cast<float>(kMenuKeyboardSlots) <= right;
  const uint32_t columns = fits ? kMenuKeyboardSlots : kMenuKeyboardSlots / 2;
  return {x + pitch * static_cast<float>(slot % columns),
          y + rowPitch * static_cast<float>(slot / columns)};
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

// The atlas's pieces of the frame and its geometry on a screen of width x height.
template <typename Piece> struct MenuFrameArt {
  const Piece *dark;
  const Piece *slices[3][3];
  const Piece *rule;
  float inset;
  float corner;
  float ruleLeft;
  float ruleRight;
  float headerRule;
  float footerRule;
  float width;
  float height;
};

// How far the backdrop goes on past the screen at each side, and above and below it (view.hpp).
struct MenuBeyond {
  float x = 0.0F;
  float y = 0.0F;
};

// The backdrop, the paper panel in its nine slices and the rules under the header and over the
// footer, down to `bottom`; with `closed` the panel's lower edge is on the screen, else the frame
// is only its top, over a screen the game draws.
template <typename Canvas, typename Piece>
void drawMenuFrame(Canvas &canvas, const MenuFrameArt<Piece> &art, float bottom, bool closed,
                   bool footer, const MenuBeyond &beyond = {}) {
  canvas.piece(*art.dark, -beyond.x, -beyond.y, art.width + 2.0F * beyond.x,
               bottom + beyond.y + (closed ? beyond.y : 0.0F));
  const float right = art.width - art.inset;
  const float foot = closed ? art.height - art.inset : bottom;
  const float xs[] = {art.inset, art.inset + art.corner, right - art.corner, right};
  const float ys[] = {art.inset, art.inset + art.corner, closed ? foot - art.corner : foot, foot};
  for (size_t row = 0; row < (closed ? 3U : 2U); ++row) {
    for (size_t column = 0; column < 3; ++column) {
      canvas.piece(*art.slices[row][column], xs[column], ys[row], xs[column + 1] - xs[column],
                   ys[row + 1] - ys[row]);
    }
  }
  // A rule a point thick, its middle on the art's line.
  constexpr float kRule = 1.0F;
  const float ruleWidth = art.ruleRight - art.ruleLeft;
  canvas.piece(*art.rule, art.ruleLeft, art.headerRule - kRule / 2.0F, ruleWidth, kRule);
  if (closed && footer) {
    canvas.piece(*art.rule, art.ruleLeft, art.footerRule - kRule / 2.0F, ruleWidth, kRule);
  }
}

} // namespace z3dmods

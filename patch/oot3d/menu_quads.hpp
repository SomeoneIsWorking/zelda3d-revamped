// A menu's quads moved after the game builds them: their places from the game's own tables,
// shifted, and set again into the built batch with QuadBatch_SetRects (decomp docs/pause.md,
// docs/file_select.md).
#pragma once

#include "game.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// Far enough across that a quad is off every screen.
inline constexpr float kOffScreen = 1000.0F;
// BACK in the top screen's corner, past the touch screen's left edge.
inline constexpr float kCorneredBack = -kWideMargin;

// A menu's tables of its quads' places and sizes, x and y, width and height.
struct QuadTables {
  uintptr_t positions;
  uintptr_t sizes;
};

// A run of a batch's quads.
struct QuadRange {
  uint32_t first;
  uint32_t count;
};

// `quads` of `batch`, built from `tables`, moved across by `dx` and down by `dy`.
void shiftQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads, float dx,
                float dy = 0.0F);

// A place of the touch screen's that quads are sized about, and moved by.
struct QuadPlacing {
  float x;
  float y;
  float scale;
  float dy;
};

// `quads` of `batch`, built from `tables`, sized about a point and moved down.
void placeQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads,
                const QuadPlacing &placing);

// Trims the cells of `count` quads of `batch`, whose cells `uvs` holds: drawn larger than on the
// 3DS, a cell read up to its edge takes in the art beside it, a line at each join of a panel's
// pieces and at the edge of a button's word (issue 0060, 0112). A panel's ends stop at the texel
// its stretched middle is drawn from; a word loses half a texel all round.
void trimCells(uintptr_t batch, const QuadTables &tables, const QuadTables &uvs, uint32_t count);

} // namespace z3dmods::oot3d

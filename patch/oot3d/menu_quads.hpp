// A menu's quads moved after the game builds them: their places from the game's own tables,
// shifted, and set again into the built batch with QuadBatch_SetRects (decomp docs/pause.md,
// docs/file_select.md).
#pragma once

#include "../common/view.hpp"
#include "game.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// Far enough across that a quad is off every screen.
inline constexpr float kOffScreen = 1000.0F;
// A quad's four corners, three floats each, in QuadBatch.corners: top left, top right, bottom
// left, bottom right.
inline constexpr uint32_t kQuadCorners = 4;
inline constexpr uint32_t kCornerFloats = 3;
inline constexpr uint32_t kCornerSize = kCornerFloats * sizeof(float);
inline constexpr uint32_t kQuadCornersSize = kQuadCorners * kCornerSize;
// What moves BACK from the touch screen's bottom left corner to the view's.
inline Shift backShift() {
  return {-kWideMargin + view().toLeft(), view().toFoot()};
}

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

// `quads` of `batch`, built from `tables`, moved.
void shiftQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads, const Shift &shift);

// BACK's two quads and BACK lit's three, of a menu whose BACK alone is moved: to the view's corner,
// and again wherever the view's shape has changed since.
class CorneredBack {
public:
  // `backs` are the runs of `batch`'s quads, just built from `tables`.
  void build(uintptr_t batch, const QuadTables &tables, const QuadRange (&backs)[2]);
  // Before the menu is drawn.
  void follow(uintptr_t batch);

private:
  QuadTables tables_{};
  QuadRange backs_[2]{};
  Shift placed_;
};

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

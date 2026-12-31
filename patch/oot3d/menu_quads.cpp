#include "menu_quads.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {

// The game's QuadBatch_ApplyOffsets, from hooks.s.
void applyOffsetsGame(uintptr_t batch);

namespace {

using SetRectsFn = void (*)(void *batch, const float *corner, const float *size, int32_t count,
                            int32_t first);
using SetUvsFn = SetRectsFn;

float value(uintptr_t table, uint32_t quad, uint32_t axis) {
  return guest::read<float>(table + (quad * 2 + axis) * sizeof(float));
}

// Whether a quad begins where `quad` ends across, in the same row and as high.
bool follows(const QuadTables &tables, uint32_t next, uint32_t quad) {
  return value(tables.positions, next, 0) ==
             value(tables.positions, quad, 0) + value(tables.sizes, quad, 0) &&
         value(tables.positions, next, 1) == value(tables.positions, quad, 1) &&
         value(tables.sizes, next, 1) == value(tables.sizes, quad, 1);
}

// No such quad.
constexpr uint32_t kNone = ~0U;
constexpr float kHalfTexel = 0.5F;
// Cells at least this wide are words and buttons drawn whole.
constexpr float kPicture = 80.0F;

// What a quad covers.
struct Extent {
  float left;
  float top;
  float right;
  float bottom;

  [[nodiscard]] bool within(const Extent &other) const {
    return left >= other.left && top >= other.top && right <= other.right && bottom <= other.bottom;
  }
  [[nodiscard]] bool misses(const Extent &other) const {
    return right <= other.left || left >= other.right || bottom <= other.top || top >= other.bottom;
  }
  [[nodiscard]] Extent less(const Shift &shift) const {
    return {left - shift.x, top - shift.y, right - shift.x, bottom - shift.y};
  }
};

Extent extentOf(uintptr_t corners) {
  const auto *at = reinterpret_cast<const float *>(corners);
  Extent extent{at[0], at[1], at[0], at[1]};
  for (uint32_t corner = 1; corner < kQuadCorners; ++corner) {
    const float x = at[corner * kCornerFloats];
    const float y = at[corner * kCornerFloats + 1];
    extent.left = x < extent.left ? x : extent.left;
    extent.right = x > extent.right ? x : extent.right;
    extent.top = y < extent.top ? y : extent.top;
    extent.bottom = y > extent.bottom ? y : extent.bottom;
  }
  return extent;
}

// Where a cell that would end `edge` texels across the sheet is to end beside the quad `beside`: at
// the nearest texel that one is drawn from, so that the join shows one colour. A panel's end may
// hold a darker texel or two past what its middle repeats; a middle taken from further off is left.
float joinedEdge(const QuadTables &uvs, uint32_t beside, float edge) {
  constexpr float kNear = 2.0F;
  const float from = value(uvs.positions, beside, 0);
  const float to = from + value(uvs.sizes, beside, 0);
  const float low = (from < to ? from : to) + kHalfTexel;
  const float high = (from < to ? to : from) - kHalfTexel;
  if (edge < low && low - edge < kNear) {
    return low;
  }
  return edge > high && edge - high < kNear ? high : edge;
}

// Whether `batch` holds icons of a map's, the minimap's or the dungeon map page's.
bool mapIcons(uintptr_t batch) {
  constexpr uint32_t kQuads = 8;
  constexpr uint32_t kFields[] = {kMinimapIcons, kMinimapOtherIcons, kMinimapPageIcons,
                                  kMinimapOtherPageIcons};
  if (guest::read<uintptr_t>(kMinimap + kMinimapLayout) == 0) {
    return false;
  }
  for (const uint32_t field : kFields) {
    const auto icons = guest::read<uintptr_t>(kMinimap + field);
    if (icons != 0 && guest::read<uintptr_t>(icons + kQuads) == batch) {
      return true;
    }
  }
  return false;
}

// Whether `batch` is of a page that parks quads beside the touch screen, up now, or a map's icons,
// of which those not on the map are parked there too. File select's files have their dates in
// batches of their own.
bool parksQuads(uintptr_t batch) {
  if (guest::read<uint32_t>(kFileChoose + kFileChooseActive) != 0) {
    return true;
  }
  if (guest::read<int32_t>(kDialogState) != 0 &&
      (batch == guest::read<uintptr_t>(kDialogBatches) ||
       batch == guest::read<uintptr_t>(kDialogBatches + sizeof(uint32_t)))) {
    return true;
  }
  if (guest::read<int32_t>(kSaveMenuState) != kMenuScreenClosed &&
      batch == guest::read<uintptr_t>(kSaveMenu + kSaveMenuQuads)) {
    return true;
  }
  if (guest::read<int32_t>(kMapMenuState) != kMenuScreenClosed &&
      (batch == guest::read<uintptr_t>(kMapMenu + kMapMenuQuads) ||
       batch == guest::read<uintptr_t>(kMapMenu + kMapMenuOtherQuads))) {
    return true;
  }
  return mapIcons(batch);
}

// Takes away what `batch` draws wholly outside the touch screen: what a page parks beside itself,
// where a wider or taller view would show it. BACK, which is in the view's corner and is parked
// from there, is judged by where the page's own would be.
void hideParked(uintptr_t batch) {
  constexpr Extent kTouchScreen{0.0F, 0.0F, 320.0F, 240.0F};
  // BACK's box in the touch screen's corner, its shadow past the foot in it, and a pixel more.
  constexpr float kBackWidth = 58.0F;
  constexpr float kBackHeight = 40.0F;
  constexpr float kBackShadow = 2.0F;
  const Shift shift = backShift();
  const Extent back{shift.x - 1.0F, 240.0F + shift.y - kBackHeight, shift.x + kBackWidth,
                    240.0F + shift.y + kBackShadow + 1.0F};
  const auto corners = guest::read<uintptr_t>(batch + kQuadBatchDrawnCorners);
  const auto offsets = guest::read<uintptr_t>(batch + kQuadBatchOffsets);
  const auto count = guest::read<uint32_t>(batch + kQuadBatchCount);
  for (uint32_t quad = 0; quad < count; ++quad) {
    const uintptr_t at = corners + quad * kQuadCornersSize;
    const Extent extent = extentOf(at);
    const Shift offset{value(offsets, quad, 0), value(offsets, quad, 1)};
    const bool isBack = extent.less(offset).within(back);
    if (!(isBack ? extent.less(shift) : extent).misses(kTouchScreen)) {
      continue;
    }
    for (uint32_t corner = 0; corner < kQuadCorners; ++corner) {
      auto *place = reinterpret_cast<float *>(at + corner * kCornerSize);
      place[0] = extent.left;
      place[1] = extent.top;
    }
  }
}

} // namespace

void trimCells(uintptr_t batch, const QuadTables &tables, const QuadTables &uvs, uint32_t count) {
  for (uint32_t quad = 0; quad < count; ++quad) {
    uint32_t before = kNone;
    uint32_t after = kNone;
    for (uint32_t other = 0; other < count; ++other) {
      if (other != quad && follows(tables, quad, other)) {
        before = other;
      }
      if (other != quad && follows(tables, other, quad)) {
        after = other;
      }
    }
    const float width = value(uvs.sizes, quad, 0);
    const bool picture = width >= kPicture;
    if (before == kNone && after == kNone && !picture) {
      continue;
    }
    float left = value(uvs.positions, quad, 0);
    float right = left + width;
    float top = value(uvs.positions, quad, 1);
    float bottom = top + value(uvs.sizes, quad, 1);
    // A mirrored cell runs the other way.
    const float half = width < 0.0F ? -kHalfTexel : kHalfTexel;
    if (width == 1.0F) {
      left += half;
      right = left;
    } else if (picture) {
      left += half;
      right -= half;
      top += half;
      bottom -= half;
    } else {
      left = before == kNone ? left : joinedEdge(uvs, before, left + half);
      right = after == kNone ? right : joinedEdge(uvs, after, right - half);
    }
    const float corner[] = {left, top};
    const float size[] = {right - left, bottom - top};
    guest::function<SetUvsFn>(kQuadBatchSetUvs)(reinterpret_cast<void *>(batch), corner, size, 1,
                                                static_cast<int32_t>(quad));
  }
}

void CorneredBack::build(uintptr_t batch, const QuadTables &tables, const QuadRange (&backs)[2]) {
  tables_ = tables;
  backs_[0] = backs[0];
  backs_[1] = backs[1];
  placed_ = {};
  follow(batch);
}

void CorneredBack::follow(uintptr_t batch) {
  const Shift shift = backShift();
  if (shift == placed_) {
    return;
  }
  placed_ = shift;
  for (const QuadRange &quads : backs_) {
    shiftQuads(batch, tables_, quads, shift);
  }
}

void shiftQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads, const Shift &shift) {
  for (uint32_t quad = quads.first; quad < quads.first + quads.count; ++quad) {
    const float corner[] = {value(tables.positions, quad, 0) + shift.x,
                            value(tables.positions, quad, 1) + shift.y};
    guest::function<SetRectsFn>(kQuadBatchSetRects)(
        reinterpret_cast<void *>(batch), corner,
        reinterpret_cast<const float *>(tables.sizes + quad * 2 * sizeof(float)), 1,
        static_cast<int32_t>(quad));
  }
}

// QuadBatch_ApplyOffsets, overridden: every quad's drawn corners, set in each update just before
// they are uploaded.
void applyOffsets(uintptr_t batch) {
  applyOffsetsGame(batch);
  if (parksQuads(batch)) {
    hideParked(batch);
  }
}

void placeQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads,
                const QuadPlacing &placing) {
  for (uint32_t quad = quads.first; quad < quads.first + quads.count; ++quad) {
    const uintptr_t at = tables.positions + quad * 2 * sizeof(float);
    const uintptr_t sizeAt = tables.sizes + quad * 2 * sizeof(float);
    const float corner[] = {
        placing.x + (guest::read<float>(at) - placing.x) * placing.scale,
        placing.y + (guest::read<float>(at + sizeof(float)) - placing.y) * placing.scale +
            placing.dy};
    const float size[] = {guest::read<float>(sizeAt) * placing.scale,
                          guest::read<float>(sizeAt + sizeof(float)) * placing.scale};
    guest::function<SetRectsFn>(kQuadBatchSetRects)(reinterpret_cast<void *>(batch), corner, size,
                                                    1, static_cast<int32_t>(quad));
  }
}

} // namespace z3dmods::oot3d

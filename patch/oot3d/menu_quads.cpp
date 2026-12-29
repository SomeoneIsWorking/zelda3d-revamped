#include "menu_quads.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

namespace z3dmods::oot3d {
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

void shiftQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads, float dx, float dy) {
  for (uint32_t quad = quads.first; quad < quads.first + quads.count; ++quad) {
    const float corner[] = {guest::read<float>(tables.positions + quad * 2 * sizeof(float)) + dx,
                            guest::read<float>(tables.positions + (quad * 2 + 1) * sizeof(float)) + dy};
    guest::function<SetRectsFn>(kQuadBatchSetRects)(
        reinterpret_cast<void *>(batch), corner,
        reinterpret_cast<const float *>(tables.sizes + quad * 2 * sizeof(float)), 1,
        static_cast<int32_t>(quad));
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

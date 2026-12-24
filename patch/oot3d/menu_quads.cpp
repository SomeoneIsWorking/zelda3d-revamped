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

} // namespace

void trimJoins(uintptr_t batch, const QuadTables &tables, const QuadTables &uvs, uint32_t count) {
  for (uint32_t quad = 0; quad < count; ++quad) {
    bool left = false;
    bool right = false;
    for (uint32_t other = 0; other < count; ++other) {
      if (other != quad) {
        left = left || follows(tables, quad, other);
        right = right || follows(tables, other, quad);
      }
    }
    if (!left && !right) {
      continue;
    }
    const float width = value(uvs.sizes, quad, 0);
    // A mirrored cell runs the other way.
    const float half = width < 0.0F ? -0.5F : 0.5F;
    const float corner[] = {value(uvs.positions, quad, 0) + (left ? half : 0.0F),
                            value(uvs.positions, quad, 1)};
    const float size[] = {width - (left ? half : 0.0F) - (right ? half : 0.0F),
                          value(uvs.sizes, quad, 1)};
    guest::function<SetUvsFn>(kQuadBatchSetUvs)(reinterpret_cast<void *>(batch), corner, size, 1,
                                                static_cast<int32_t>(quad));
  }
}

void shiftQuads(uintptr_t batch, const QuadTables &tables, QuadRange quads, float dx) {
  for (uint32_t quad = quads.first; quad < quads.first + quads.count; ++quad) {
    const float corner[] = {guest::read<float>(tables.positions + quad * 2 * sizeof(float)) + dx,
                            guest::read<float>(tables.positions + (quad * 2 + 1) * sizeof(float))};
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

#include "model_cut.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

struct Corner {
  float at[3];
};

// Coplanar ends on the line belong to both sides.
constexpr float kLineSlack = 1.0F;

bool falls(const Side &side, const Corner *const (&corners)[3]) {
  float across = 0.0F;
  uint32_t past = 0;
  const float slack = side.reach == Reach::Any ? kLineSlack : -kLineSlack;
  for (const Corner *const corner : corners) {
    across += corner->at[2 - side.axis] / 3.0F;
    if ((corner->at[side.axis] - side.line) * side.way > slack) {
      ++past;
    } else if (side.reach == Reach::Whole) {
      return false;
    }
  }
  return past != 0 && across >= side.low && across < side.high;
}

// A triangle with one corner three times over draws nothing.
template <typename Index>
void cutTriangles(Index *indices, uint32_t count, const Corner *corners, const Side &side,
                  Cuts &cuts) {
  for (uint32_t i = 0; i + 2 < count; i += 3) {
    Index *const triangle = indices + i;
    if (!falls(side, {corners + triangle[0], corners + triangle[1], corners + triangle[2]})) {
      continue;
    }
    if (cuts.taken == cuts.room) {
      return;
    }
    cuts.triangles[cuts.taken] = {.indices = triangle,
                                  .second = triangle[1],
                                  .third = triangle[2],
                                  .wide = sizeof(Index) == sizeof(uint16_t)};
    ++cuts.taken;
    triangle[1] = triangle[0];
    triangle[2] = triangle[0];
  }
}

template <typename Index> void restore(const Cuts::Triangle &cut) {
  auto *const triangle = static_cast<Index *>(cut.indices);
  triangle[1] = static_cast<Index>(cut.second);
  triangle[2] = static_cast<Index>(cut.third);
}

} // namespace

void putBack(Cuts &cuts) {
  // The last first: a triangle two passages cut is whole again only after both.
  while (cuts.taken != 0) {
    --cuts.taken;
    const Cuts::Triangle &cut = cuts.triangles[cuts.taken];
    if (cut.wide) {
      restore<uint16_t>(cut);
    } else {
      restore<uint8_t>(cut);
    }
  }
}

void cutModel(const uint8_t *cmb, const void *model, const Side &side, Cuts &cuts) {
  const uint8_t *const skeleton = cmb + guest::read<uint32_t>(cmb, kCmbSkeletonMeshes);
  const uint8_t *const vertices = cmb + guest::read<uint32_t>(cmb, kCmbVertices);
  const uint8_t *const positions = vertices + guest::read<uint32_t>(vertices, kCmbPositions);
  const void *const buffer = guest::read<const void *>(model, kCmbModelIndexBuffer);
  auto *const indices = guest::read<uint8_t *>(buffer, kGlBufferObjectData);
  const uint8_t *const shapes = skeleton + guest::read<uint32_t>(skeleton, kCmbShapes);
  const uint32_t count = guest::read<uint32_t>(shapes, kCmbCount);
  for (uint32_t i = 0; i < count; ++i) {
    const uint8_t *const shape =
        shapes + guest::read<uint16_t>(shapes, kCmbShapeTable + i * sizeof(uint16_t));
    // The rooms' places are all floats, unscaled.
    if (guest::read<uint16_t>(shape, kCmbShapePositionType) != kGlFloat ||
        guest::read<float>(shape, kCmbShapePositionScale) != 1.0F) {
      continue;
    }
    const auto *const corners = reinterpret_cast<const Corner *>(
        positions + guest::read<uint32_t>(shape, kCmbShapePositions));
    const uint32_t sets = guest::read<uint16_t>(shape, kCmbShapeSets);
    for (uint32_t k = 0; k < sets; ++k) {
      const uint8_t *const set =
          shape + guest::read<uint16_t>(shape, kCmbShapeSetTable + k * sizeof(uint16_t));
      const uint8_t *const primitive = set + guest::read<uint32_t>(set, kCmbSetPrimitive);
      uint8_t *const first = indices + guest::read<uint16_t>(primitive, kCmbPrimitiveFirst) * 2U;
      const uint32_t length = guest::read<uint16_t>(primitive, kCmbPrimitiveCount);
      if (guest::read<uint16_t>(primitive, kCmbPrimitiveType) == kGlUnsignedShort) {
        cutTriangles(reinterpret_cast<uint16_t *>(first), length, corners, side, cuts);
      } else {
        cutTriangles(first, length, corners, side, cuts);
      }
    }
  }
}

} // namespace z3dmods::mm3d

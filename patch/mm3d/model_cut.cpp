#include "model_cut.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {
namespace {

struct Corner {
  float at[3];
};

using AllocFn = void *(*)(uintptr_t heap, uint32_t size, uintptr_t tag);
using FreeFn = void (*)(uintptr_t heap, void *memory);

// The game names its allocations; ours has no name.
constexpr uintptr_t kUntagged = 0;
// A list's first length: most sections' cuts fit in it.
constexpr uint32_t kFirstRoom = 4096;

// Coplanar ends on the line belong to both sides.
constexpr float kLineSlack = 1.0F;
// One that lies on the line with all its corners, a wall across the way, is past it for neither.
constexpr float kOnLine = 0.5F;

bool falls(const Side &side, const Corner *const (&corners)[3]) {
  float across = 0.0F;
  uint32_t past = 0;
  bool onLine = true;
  const float slack = side.reach == Reach::Any ? kLineSlack : -kLineSlack;
  for (const Corner *const corner : corners) {
    across += corner->at[2 - side.axis] / 3.0F;
    const float by = (corner->at[side.axis] - side.line) * side.way;
    onLine = onLine && by < kOnLine && by > -kOnLine;
    if (by > slack) {
      ++past;
    } else if (side.reach == Reach::Whole) {
      return false;
    }
  }
  return past != 0 && !onLine && across >= side.low && across < side.high;
}

// Writes a triangle's last two corners wherever the model has its indices.
template <typename Index>
void write(const Cuts &cuts, const Cuts::Triangle &cut, uint32_t second, uint32_t third) {
  uint8_t *const places[] = {cuts.file, cuts.copy};
  for (uint8_t *const indices : places) {
    if (indices != nullptr) {
      auto *const triangle = reinterpret_cast<Index *>(indices + cut.at);
      triangle[1] = static_cast<Index>(second);
      triangle[2] = static_cast<Index>(third);
    }
  }
}

Cuts::Triangle *allocate(uint32_t room) {
  return static_cast<Cuts::Triangle *>(
      guest::function<AllocFn>(kHeapAlloc)(kGameHeap, room * sizeof(Cuts::Triangle), kUntagged));
}

// Makes the list twice as long; false without memory for it.
bool grow(Cuts &cuts) {
  Cuts::Triangle *const longer = allocate(cuts.room * 2);
  if (longer == nullptr) {
    return false;
  }
  for (uint32_t i = 0; i < cuts.taken; ++i) {
    longer[i] = cuts.triangles[i];
  }
  guest::function<FreeFn>(kHeapFree)(kGameHeap, cuts.triangles);
  cuts.triangles = longer;
  cuts.room *= 2;
  return true;
}

// A triangle with one corner three times over draws nothing.
template <typename Index>
void cutTriangles(uint32_t first, uint32_t count, const Corner *corners, const Side &side,
                  Cuts &cuts) {
  for (uint32_t i = 0; i + 2 < count; i += 3) {
    const uint32_t at = first + i * sizeof(Index);
    const auto *const triangle = reinterpret_cast<const Index *>(cuts.file + at);
    if (!falls(side, {corners + triangle[0], corners + triangle[1], corners + triangle[2]})) {
      continue;
    }
    if (cuts.taken == cuts.room && !grow(cuts)) {
      return;
    }
    Cuts::Triangle &cut = cuts.triangles[cuts.taken];
    cut = {.at = at,
           .second = triangle[1],
           .third = triangle[2],
           .wide = sizeof(Index) == sizeof(uint16_t)};
    ++cuts.taken;
    write<Index>(cuts, cut, triangle[0], triangle[0]);
  }
}

} // namespace

void putBack(Cuts &cuts) {
  // The last first: a triangle two passages cut is whole again only after both.
  while (cuts.taken != 0) {
    --cuts.taken;
    const Cuts::Triangle &cut = cuts.triangles[cuts.taken];
    if (cut.wide) {
      write<uint16_t>(cuts, cut, cut.second, cut.third);
    } else {
      write<uint8_t>(cuts, cut, cut.second, cut.third);
    }
  }
}

bool startCuts(Cuts &cuts, uint8_t *cmb) {
  cuts = {.triangles = allocate(kFirstRoom),
          .file = cmb + guest::read<uint32_t>(cmb, kCmbIndices),
          .copy = nullptr,
          .taken = 0,
          .room = kFirstRoom};
  return cuts.triangles != nullptr;
}

void forget(Cuts &cuts) {
  if (cuts.triangles != nullptr) {
    guest::function<FreeFn>(kHeapFree)(kGameHeap, cuts.triangles);
    cuts.triangles = nullptr;
  }
  cuts.taken = 0;
}

uint8_t *drawnIndices(const void *model) {
  const void *const buffer = guest::read<const void *>(model, kCmbModelIndexBuffer);
  return guest::read<uint8_t *>(buffer, kGlBufferObjectData);
}

void cutModel(const uint8_t *cmb, const Side &side, Cuts &cuts) {
  const uint8_t *const skeleton = cmb + guest::read<uint32_t>(cmb, kCmbSkeletonMeshes);
  const uint8_t *const vertices = cmb + guest::read<uint32_t>(cmb, kCmbVertices);
  const uint8_t *const positions = vertices + guest::read<uint32_t>(vertices, kCmbPositions);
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
      const uint32_t first = guest::read<uint16_t>(primitive, kCmbPrimitiveFirst) * 2U;
      const uint32_t length = guest::read<uint16_t>(primitive, kCmbPrimitiveCount);
      if (guest::read<uint16_t>(primitive, kCmbPrimitiveType) == kGlUnsignedShort) {
        cutTriangles<uint16_t>(first, length, corners, side, cuts);
      } else {
        cutTriangles<uint8_t>(first, length, corners, side, cuts);
      }
    }
  }
}

} // namespace z3dmods::mm3d

// The passage by the stairs between South and East Clock Town walked right through
// (docs/plans/0176): each section's collision closes it with a wall where the other's begins. The
// walls are moved on, the floor and sides that end on them with them, before the game sorts the
// scene's collision.
#include "../common/guest.hpp"
#include "options.hpp"
#include "symbols.hpp"
#include "town_passages.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's BgCheck_Allocate, from hooks.s.
void allocateCollisionGame(void *context, void *play, void *header);

namespace {

struct Corner {
  int16_t x, y, z;
};

// A wall across a passage: the plane x, the passage's two sides, and where it goes.
struct EndWall {
  uint32_t scene;
  int16_t x;
  int16_t sides[2];
  int16_t to;
};

constexpr EndWall kEndWalls[] = {
    {kEntranceSceneTownFirst + 3, 448, {-1195, -1039}, 528}, // South's, toward East
    {kEntranceSceneTownFirst, 160, {-835, -679}, 80},        // East's, toward South
};

bool holds(const EndWall &wall, int16_t x, const Corner &corner) {
  return corner.x == x && (corner.z == wall.sides[0] || corner.z == wall.sides[1]);
}

void moveWall(const void *header, const EndWall &wall) {
  auto *const corners = guest::read<Corner *>(header, kCollisionVertices);
  const uint32_t cornerCount = guest::read<uint16_t>(header, kCollisionVertexCount);
  for (uint32_t i = 0; i < cornerCount; ++i) {
    if (holds(wall, wall.x, corners[i])) {
      corners[i].x = wall.to;
    }
  }
  auto *const polygons = guest::read<uint8_t *>(header, kCollisionPolygons);
  const uint32_t count = guest::read<uint16_t>(header, kCollisionPolygonCount);
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t *const polygon = polygons + i * kCollisionPolygonSize;
    const auto normal = guest::read<int16_t>(polygon, kCollisionPolygonNormal);
    if (normal != INT16_MAX && normal != -INT16_MAX) {
      continue;
    }
    const uint32_t corner =
        guest::read<uint16_t>(polygon, kCollisionPolygonCorners) & kCollisionVertexMask;
    if (holds(wall, wall.to, corners[corner])) {
      const auto to = static_cast<float>(wall.to);
      guest::write(polygon, kCollisionPolygonDistance, normal > 0 ? -to : to);
    }
  }
}

} // namespace

// BgCheck_Allocate, overridden (hooks.s).
void allocateCollision(void *context, void *play, void *header) {
  if (options().walkThroughTown != 0) {
    const uint32_t scene =
        guest::read<uint16_t>(kCommonData + kCommonEntrance) >> kEntranceSceneShift;
    for (const EndWall &wall : kEndWalls) {
      if (wall.scene == scene) {
        moveWall(header, wall);
      }
    }
  }
  allocateCollisionGame(context, play, header);
}

} // namespace z3dmods::mm3d

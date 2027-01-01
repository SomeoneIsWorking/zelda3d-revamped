// Clock Town's collision where it is walked right through (docs/plans/0176). The passage by the
// stairs between South and East is closed in each section by a wall where the other's begins, and
// South's wall by the Laundry Pool ends before its floor, another is wider than the way on. They
// are moved, the floor and sides that end on them with them, before the game sorts the scene's
// collision.
#include "../common/guest.hpp"
#include "options.hpp"
#include "symbols.hpp"
#include "town_passages.hpp"
#include "town_scenes.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The game's BgCheck_Allocate, from hooks.s.
void allocateCollisionGame(void *context, void *play, void *header);

namespace {

struct Corner {
  int16_t x, y, z;
};

// A wall's end by a passage: its x, the z of its one or two corners, and the x they go to.
struct EndWall {
  uint16_t entrance; // of its section
  int16_t x;
  int16_t sides[2];
  int16_t to;
};

constexpr uint16_t kEast = kEntranceSceneTownFirst << kEntranceSceneShift;
constexpr uint16_t kSouth = (kEntranceSceneTownFirst + 3) << kEntranceSceneShift;
constexpr EndWall kEndWalls[] = {
    {kSouth, 448, {-1195, -1039}, 528}, // South's, toward East
    {kEast, 160, {-835, -679}, 80},     // East's, toward South
    // South's side wall toward the Laundry Pool, which the floor goes on past.
    {kSouth, -1204, {640, 640}, -1324},
};

// The Laundry Pool's mouth is 80 wide, South's way to it 115. South's other side wall leans in to
// it, and so does the wall beside the mouth, which lies in the same place: one wall in both, which
// leads Link in and keeps the camera out of the rock.
struct Lean {
  uint16_t entrance;
  int16_t x, z; // the end that moves
  int16_t toX, toZ;
  int16_t was[3]; // the wall's normal
};

constexpr uint16_t kLaundryPool = (kEntranceSceneTownFirst + 4) << kEntranceSceneShift;
constexpr Lean kLeans[] = {
    {kSouth, -1324, 755, -1324, 700, {0, 0, -INT16_MAX}},
    {kLaundryPool, -1120, 600, -884, 470, {INT16_MAX, 0, 0}},
};
constexpr int16_t kLeaning[3] = {4949, 0, -32391};

void leanWall(const void *header, const Lean &lean) {
  auto *const corners = guest::read<Corner *>(header, kCollisionVertices);
  const uint32_t cornerCount = guest::read<uint16_t>(header, kCollisionVertexCount);
  for (uint32_t i = 0; i < cornerCount; ++i) {
    if (corners[i].x == lean.x && corners[i].z == lean.z) {
      corners[i].x = lean.toX;
      corners[i].z = lean.toZ;
    }
  }
  auto *const polygons = guest::read<uint8_t *>(header, kCollisionPolygons);
  const uint32_t count = guest::read<uint16_t>(header, kCollisionPolygonCount);
  for (uint32_t i = 0; i < count; ++i) {
    uint8_t *const polygon = polygons + i * kCollisionPolygonSize;
    bool leans = true;
    for (uint32_t axis = 0; axis < 3; ++axis) {
      leans = leans && guest::read<int16_t>(polygon, kCollisionPolygonNormal +
                                                         axis * sizeof(int16_t)) == lean.was[axis];
    }
    bool moved = false;
    for (uint32_t k = 0; k < 3; ++k) {
      const Corner &corner =
          corners[guest::read<uint16_t>(polygon, kCollisionPolygonCorners + k * sizeof(uint16_t)) &
                  kCollisionVertexMask];
      moved = moved || (corner.x == lean.toX && corner.z == lean.toZ);
    }
    if (leans && moved) {
      for (uint32_t axis = 0; axis < 3; ++axis) {
        guest::write(polygon, kCollisionPolygonNormal + axis * sizeof(int16_t), kLeaning[axis]);
      }
      guest::write(polygon, kCollisionPolygonDistance,
                   -static_cast<float>(kLeaning[0] * lean.toX + kLeaning[2] * lean.toZ) /
                       static_cast<float>(INT16_MAX));
    }
  }
}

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
    const auto scene = static_cast<uint32_t>(guest::read<int16_t>(play, kPlaySceneNum));
    for (const EndWall &wall : kEndWalls) {
      if (sceneOf(wall.entrance) == scene) {
        moveWall(header, wall);
      }
    }
    for (const Lean &lean : kLeans) {
      if (sceneOf(lean.entrance) == scene) {
        leanWall(header, lean);
      }
    }
  }
  allocateCollisionGame(context, play, header);
  prepareTownScenes(play);
}

} // namespace z3dmods::mm3d

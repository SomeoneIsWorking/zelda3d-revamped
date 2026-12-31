#include "menu_room.hpp"

#include "../common/guest.hpp"
#include "symbols.hpp"

namespace z3dmods::mm3d {

// The game's, from hooks.s.
void drawMenuLayoutGame(void *renderer, const void *layout);

namespace {

inline constexpr int kColumns = 4;
inline constexpr int kViewFloats = 3 * kColumns;
inline constexpr int kProjectionFloats = 4 * kColumns;

// The layouts from which a queue stands on another wall, in the order drawn.
struct Run {
  const void *layout;
  bool flat;
  WallMatrix wall;
};
inline constexpr int kRuns = 12;
constinit Run runs[kRuns] = {};
constinit int runCount = 0;

// The queue's own view and projection, read at its first layout.
struct Camera {
  float view[kViewFloats];
  float projection[kProjectionFloats];
};
constinit Camera flat = {};
constinit bool flatRead = false;

void set(void *renderer, const Camera &camera) {
  using SetFn = void (*)(void *, const float *);
  guest::function<SetFn>(kLayoutRendererSetProjection)(renderer, camera.projection);
  guest::function<SetFn>(kLayoutRendererSetView)(renderer, camera.view);
}

// The flat camera with everything drawn through it stood on `wall`, dividing by 1 and the depth.
void stand(void *renderer, const WallMatrix &wall) {
  static constinit Camera walled = {};
  for (int i = 0; i < kViewFloats; ++i) {
    const float *row = flat.view + i / kColumns * kColumns;
    const int column = i % kColumns;
    walled.view[i] = row[0] * wall.rows[column] + row[1] * wall.rows[kColumns + column] +
                     row[2] * wall.rows[2 * kColumns + column] +
                     (column == kColumns - 1 ? row[kColumns - 1] : 0.0F);
  }
  constexpr int kDepth = 2;
  constexpr int kAlone = 3;
  constexpr int kClipZ = 2 * kColumns;
  constexpr int kClipW = 3 * kColumns;
  // The depth buffer is not asked, so all of it lies midway.
  constexpr float kMidway = -0.5F;
  for (int i = 0; i < kProjectionFloats; ++i) {
    walled.projection[i] = flat.projection[i];
  }
  walled.projection[kClipW + kDepth] = 1.0F;
  walled.projection[kClipW + kAlone] = 1.0F - flat.view[2 * kColumns + kAlone];
  for (int i = 0; i < kColumns; ++i) {
    walled.projection[kClipZ + i] = walled.projection[kClipW + i] * kMidway;
  }
  set(renderer, walled);
}

} // namespace

void clearWalls() {
  runCount = 0;
}

void standFrom(const void *layout, const WallMatrix *wall) {
  if (runCount == kRuns) {
    return;
  }
  Run &run = runs[runCount++];
  run.layout = layout;
  run.flat = wall == nullptr;
  if (wall != nullptr) {
    run.wall = *wall;
  }
}

void startWallQueue() {
  flatRead = false;
}

void drawMenuLayout(void *renderer, const void *layout) {
  if (runCount != 0 && !flatRead) {
    const auto *from = static_cast<const uint8_t *>(renderer);
    for (int i = 0; i < kViewFloats; ++i) {
      flat.view[i] = guest::read<float>(from, kLayoutRendererView + i * sizeof(float));
    }
    for (int i = 0; i < kProjectionFloats; ++i) {
      flat.projection[i] = guest::read<float>(from, kLayoutRendererProjection + i * sizeof(float));
    }
    flatRead = true;
  }
  for (int i = 0; i < runCount; ++i) {
    if (runs[i].layout == layout) {
      if (runs[i].flat) {
        set(renderer, flat);
      } else {
        stand(renderer, runs[i].wall);
      }
      break;
    }
  }
  drawMenuLayoutGame(renderer, layout);
}

} // namespace z3dmods::mm3d

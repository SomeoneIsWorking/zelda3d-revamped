// Clock Town as one place (docs/plans/0176-area-changes.md): where each section lies on one plan,
// South's own, and the lines across the passages where one section goes over into the next. The
// stairs and floors of a passage are in both its sections, and lie on each other there; only the
// Laundry Pool's place is made up.
#pragma once

#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d::town {

struct Offset {
  float x, y, z;
};

// What takes a place in a section onto the plan, by its entrance scene from the first.
inline constexpr Offset kSections[] = {
    {288.0F, 0.0F, -360.0F},  // East
    {-204.0F, 0.0F, 0.0F},    // West
    {-21.0F, 0.0F, -653.0F},  // North
    {0.0F, 0.0F, 0.0F},       // South
    {-100.0F, 16.0F, 277.0F}, // the Laundry Pool
};

static_assert(sizeof(kSections) / sizeof(kSections[0]) ==
              kEntranceSceneTownLast - kEntranceSceneTownFirst + 1);

enum class Axis : uint8_t { X, Z };

struct Passage {
  uint16_t entrance; // the exit's
  Axis axis;
  int8_t way;     // the sign of the way out
  int16_t line;   // on the plan; past it the next section takes over
  int16_t middle; // of the way, across it
  // Where the next section's walls leave him standing room across the way, if it is narrower.
  int16_t low = INT16_MIN;
  int16_t high = INT16_MAX;
};

inline constexpr Passage kPassages[] = {
    {0xD620, Axis::Z, -1, -2150, -281}, // South to North
    {0xD840, Axis::Z, 1, -2150, -281},
    {0xD230, Axis::X, 1, 450, -1117}, // South to East, by the stairs (town_ground.cpp)
    {0xD820, Axis::X, -1, 446, -1117},
    {0xD210, Axis::X, 1, 800, -187}, // South to East, below
    {0xD870, Axis::X, -1, 800, -120},
    {0xD420, Axis::X, -1, -1304, -1100}, // South to West, by the stairs
    {0xD830, Axis::X, 1, -1304, -1100},
    {0xD410, Axis::X, -1, -1085, -100}, // South to West, below
    {0xD850, Axis::X, 1, -1085, -100},
    {0xDA00, Axis::X, -1, -1262, 672, 650, 694}, // South to the Laundry Pool
    {0xD860, Axis::X, 1, -1270, 672},
    {0xD250, Axis::X, 1, 960, -2437}, // North to East
    {0xD610, Axis::X, -1, 960, -2437},
};

inline bool in(uint16_t entrance) {
  const uint32_t scene = entrance >> kEntranceSceneShift;
  return scene >= kEntranceSceneTownFirst && scene <= kEntranceSceneTownLast;
}

// Whether a passage leaves the section of `from`; they stand in pairs, there and back.
inline bool joins(const Passage &passage, uint16_t from) {
  const auto index = static_cast<uint32_t>(&passage - kPassages);
  return kPassages[index ^ 1U].entrance >> kEntranceSceneShift == from >> kEntranceSceneShift;
}

inline const Offset &offsetOf(uint16_t entrance) {
  return kSections[(entrance >> kEntranceSceneShift) - kEntranceSceneTownFirst];
}

inline const Passage *passageTo(uint16_t entrance) {
  for (const Passage &passage : kPassages) {
    if (passage.entrance == entrance) {
      return &passage;
    }
  }
  return nullptr;
}

// How far behind a passage's line, and to each side of its middle, a section has only its stand-in
// of the next one.
inline constexpr int16_t kStandInDepth = 500;
inline constexpr int16_t kStandInSide = 100;

} // namespace z3dmods::mm3d::town

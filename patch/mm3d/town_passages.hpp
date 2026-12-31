// Clock Town as one place (docs/plans/0176-area-changes.md): where each section lies on one plan,
// South's own, and the lines across the passages where one section goes over into the next. The
// models of the five were cut from one town; only the Laundry Pool's place is made up.
#pragma once

#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::mm3d::town {

struct Offset {
  float x, y, z;
};

// What takes a place in a section onto the plan, by its entrance scene from the first.
inline constexpr Offset kSections[] = {
    {480.0F, 0.0F, -360.0F},  // East
    {-400.0F, 0.0F, 0.0F},    // West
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
  int16_t ground; // where that section's ground begins, if past the line; else the line
};

inline constexpr Passage kPassages[] = {
    {0xD620, Axis::Z, -1, -2150, -2150}, // South to North
    {0xD840, Axis::Z, 1, -2150, -2150},
    {0xD230, Axis::X, 1, 425, 642}, // South to East, by the stairs
    {0xD820, Axis::X, -1, 665, 446},
    {0xD210, Axis::X, 1, 900, 900}, // South to East, below
    {0xD870, Axis::X, -1, 900, 900},
    {0xD420, Axis::X, -1, -1385, -1402}, // South to West, by the stairs
    {0xD830, Axis::X, 1, -1420, -1402},
    {0xD410, Axis::X, -1, -1180, -1180}, // South to West, below
    {0xD850, Axis::X, 1, -1182, -1182},
    {0xDA00, Axis::X, -1, -1270, -1270}, // South to the Laundry Pool
    {0xD860, Axis::X, 1, -1270, -1270},
    {0xD250, Axis::X, 1, 1000, 1000}, // North to East
    {0xD610, Axis::X, -1, 1000, 1000},
};

inline bool in(uint16_t entrance) {
  const uint32_t scene = entrance >> kEntranceSceneShift;
  return scene >= kEntranceSceneTownFirst && scene <= kEntranceSceneTownLast;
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

} // namespace z3dmods::mm3d::town

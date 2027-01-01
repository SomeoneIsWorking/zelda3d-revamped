// Clock Town's plan (town_plan.hpp) by the game's entrances.
#pragma once

#include "symbols.hpp"
#include "town_plan.hpp"

#include <stdint.h>

namespace z3dmods::mm3d::town {

static_assert(kFirstSection == kEntranceSceneTownFirst && kSectionShift == kEntranceSceneShift &&
              kSectionCount == kEntranceSceneTownLast - kEntranceSceneTownFirst + 1);

inline bool in(uint16_t entrance) {
  const uint32_t scene = entrance >> kEntranceSceneShift;
  return scene >= kEntranceSceneTownFirst && scene <= kEntranceSceneTownLast;
}

inline const Offset &offsetOf(uint16_t entrance) {
  return kSections[(entrance >> kEntranceSceneShift) - kEntranceSceneTownFirst].offset;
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

// The target arrow's turn drawn at an in-between's place between two ticks
// (docs/plans/replay-interpolation.md): Target_Draw turns it by a step a tick.
#pragma once

#include "slot_link.hpp"

#include <stdint.h>

namespace z3dmods {

// The turn past the tick's angle, in radians, for the in-between's fraction of a step of `step`
// binary angles; slot_link's draw_fraction is 0 in every real draw.
inline float targetArrowLead(uint32_t step) {
  constexpr float kRadiansPerBinaryAngle = 6.28318530717958647692F / 65536.0F;
  return slotLink().draw_fraction * static_cast<float>(step) * kRadiansPerBinaryAngle;
}

} // namespace z3dmods

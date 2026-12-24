// The stylus on the ocarina's screen, which the player sees as The One Screen's copy of it on the
// top screen (ocarina_touch.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

struct StylusPoint {
  uint32_t x;
  uint32_t y;
};

// The point on the ocarina's own page that the copy shows where the stylus is; the stylus's own
// point while no page is up.
StylusPoint ocarinaPagePoint(const StylusPoint &stylus);
// TouchPoint_Get, overridden (hooks.s touch_point): the stylus's point and whether it is down, the
// point as ocarinaPagePoint has it.
void touchPoint(uint16_t *x, uint16_t *y, uint8_t *held);

// The pad button of the note the stylus holds, 0 for none: The One Screen gives the note mapping
// the pad's own buttons alone.
uint32_t touchedNote();

} // namespace z3dmods::oot3d

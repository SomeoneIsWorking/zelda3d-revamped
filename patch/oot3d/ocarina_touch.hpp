// Where the ocarina's page is on the top screen, and the stylus on it (ocarina_touch.cpp).
#pragma once

#include "one_screen.hpp"
#include "stylus.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// Where the page that is up goes: small in a corner of the picture while notes are played, the song
// list nearly as large as the picture.
PagePlace ocarinaPlace();
// The point on the page that is up, the ocarina's own or one that takes the whole picture, that
// shows where the stylus is; the stylus's own point while none is.
StylusPoint ocarinaPagePoint(const StylusPoint &stylus);
// TouchPoint_Get, overridden (hooks.s touch_point): the stylus's point and whether it is down, the
// point as ocarinaPagePoint has it.
void touchPoint(uint16_t *x, uint16_t *y, uint8_t *held);

} // namespace z3dmods::oot3d

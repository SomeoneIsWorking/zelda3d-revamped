// The stylus on the picture. The game's own point is kept some pixels inside the touch screen's
// edges, where the app holds a press beside, above or below it; the app also says where the press
// is (slot_link.hpp `stylus`), so what lies in the view's corners is pressed where it is drawn
// (stylus.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// A point of the game's own touch screen.
struct StylusPoint {
  uint32_t x;
  uint32_t y;
};

// A place in the touch screen's pixels, on it or past its edges.
struct PagePoint {
  float x;
  float y;
};

// Where the press the game has at `stylus` is.
PagePoint pressedAt(const StylusPoint &stylus);
// The game's point for a press on a page that takes the whole picture: BACK's in the view's corner
// is where the game has BACK, and a press past the canvas, or where BACK was, is a point of
// nothing.
StylusPoint onWholePage(const StylusPoint &stylus);
// The game's point for a press on whatever is up: a point of nothing while the ocarina is out,
// whose page is not drawn.
StylusPoint onPage(const StylusPoint &stylus);
// TouchPoint_Get, overridden (hooks.s touch_point): the stylus's point, as onPage has it, and
// whether it is down.
void touchPoint(uint16_t *x, uint16_t *y, uint8_t *held);

// The boss gallery hit-tests its sprites where they are drawn, by a point of its own that may be
// past the touch screen: `held`, its press's flags, then x and y, just read from the game's.
void bossGalleryStylus(uintptr_t held);

} // namespace z3dmods::oot3d

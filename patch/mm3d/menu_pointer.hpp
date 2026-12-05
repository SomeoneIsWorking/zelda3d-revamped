// The single-screen menus' pointer: the stylus, which the app moves with the mouse over the top
// screen (screens.toml touch_menus), read in top-screen pixels while a tab is up.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

struct MenuPoint {
  float x;
  float y;
};

// Input_ReadTouch's stylus while a tab is up (top_touch_screen.cpp readTouch): a press is noted
// and the touch kept from the game's own pages unless `gameTakes` holds for where it went down.
// Whether the touch was a tab's.
bool readMenuPointer(void *status, bool (*gameTakes)(const MenuPoint &));

// This frame's press, when the pointer went down on a tab this frame and the game is not given it.
bool menuPress(MenuPoint &at);

// The press taken: the screen's parts read it no more this frame.
void takeMenuPress();

} // namespace z3dmods::mm3d

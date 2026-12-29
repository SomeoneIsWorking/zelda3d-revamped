// The pause screens built our way and the stylus's hit tests of BACK and the tabs where they are
// drawn (pause_screens.cpp).
#pragma once

#include "pause_menu.hpp"
#include "pause_quads.hpp"

namespace z3dmods::oot3d {

// Where a pause screen draws its tabs' faces (Gear, Map, Items) and BACK, in the touch screen's
// pixels.
struct PauseTabs {
  Box tabs[3];
  Box back;
};
PauseTabs pauseTabs(PauseScreen screen);

// ItemMenu_Init, GearMenu_Init, MapMenu_Init and SaveMenu_Init, overridden (hooks.s): the game's
// build, then our layout.
void initItemMenu();
void initGearMenu();
void initMapMenu();
void initSaveMenu();
// The map screen's tabs and BACK placed for the menus option as it is now, once a change: the game
// builds the screen once, and the option can change after.
void placeMapMenu();
// Before the gear and save screens are drawn: their BACK and tabs where the view, whose shape may
// have changed, has its corner and foot.
void followGearQuads();
void followSaveBack();
// The overworld map's area name box, each frame the map is drawn.
void placeMapNameBox();
// ItemMenu_Draw, overridden (hooks.s): the game's pieces in its order, our inventory under the
// screen's model, the slot column under the layout at +0x40 and the prompts over all of it.
void drawItemMenu();
// Touch_InRect, overridden (hooks.s touch_in_rect): whether the stylus is in the rect in the
// phase; while a pause screen is open, BACK's and its tabs' rects are where we draw them, and
// on the ocarina's screen the stylus is where the copy of it shows (ocarina_touch.hpp).
int touchInRect(int x, int y, int width, int height, int phase);

} // namespace z3dmods::oot3d

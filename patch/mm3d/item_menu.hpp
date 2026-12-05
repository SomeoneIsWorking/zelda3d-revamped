// The single-screen Items and Masks tabs (docs/plans/single-screen-menu-mockups.md).
#pragma once

#include "pause_menu.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The tab's whole screen from the game's screen at `screen` (gItemsUiScreen or gMasksUiScreen):
// the grid with its cursor, the item under it and the slots.
void drawItemMenu(void *manager, MenuTab tab, uintptr_t screen);

// A click on a cell puts the game's cursor there, before the screen's update.
void clickItemMenu(MenuTab tab, uintptr_t screen);

} // namespace z3dmods::mm3d

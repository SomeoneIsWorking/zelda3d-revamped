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

// ItemScreen_Update overridden (hooks.s): the game's, its Left and Right steps scoped as the item
// grid's.
void updateItemScreen(void *screen, void *context);

// ItemScreen_StepColumn overridden (hooks.s): inside ItemScreen_Update on the single-screen tabs,
// which have no item buttons' column, the last column is the grid's, Items' or Masks'.
void stepItemColumn(void *screen, void *input, int32_t step, int32_t first, int32_t last);

} // namespace z3dmods::mm3d

// The single-screen Items and Masks tabs (docs/plans/single-screen-menu-mockups.md).
#pragma once

#include "menu_pointer.hpp"
#include "pause_menu.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The tab's whole screen from the game's screen at `screen` (gItemsUiScreen or gMasksUiScreen):
// the grid with its cursor, the item under it and the slots.
void drawItemMenu(void *manager, MenuTab tab, uintptr_t screen);

// A click on a cell puts the game's cursor there, before the screen's update.
void clickItemMenu(MenuTab tab, uintptr_t screen);

// Whether a touch at the point is the game's own while its Items or Masks screen is up: off the
// grid (Return and the tabs), or anywhere while an item is being moved. One on a cell is ours: the
// game would lift the cell's item where the stylus went down in the touch screen's own frame.
bool itemScreenTakes(const MenuPoint &at);

// ItemScreen_Update overridden (hooks.s): a press on a cell of the game's own screens steps the
// cursor to it first; then the game's, its Left and Right steps scoped as the item grid's.
void updateItemScreen(void *screen, void *context);

// ItemScreen_StepColumn overridden (hooks.s): inside ItemScreen_Update on the single-screen tabs,
// which have no item buttons' column, the last column is the grid's, Items' or Masks'.
void stepItemColumn(void *screen, void *input, int32_t step, int32_t first, int32_t last);

} // namespace z3dmods::mm3d

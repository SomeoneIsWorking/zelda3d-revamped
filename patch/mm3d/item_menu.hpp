// The single-screen Items and Masks tabs (docs/plans/single-screen-menu-mockups.md).
#pragma once

#include "menu_pointer.hpp"
#include "pause_menu.hpp"

#include <stdint.h>

namespace z3dmods::mm3d {

// The tab's whole screen from the game's screen at `screen` (gItemsUiScreen or gMasksUiScreen):
// the grid with its cursor, the item under it and the slots.
void drawItemMenu(void *manager, MenuTab tab, uintptr_t screen);

// A grid of items at the left of the menu, four rows of square cells `pitch` apart.
struct GridCell {
  uint8_t item = kItemIconNone;
  bool count = false;
};
struct MenuGrid {
  uint32_t columns;
  float pitch;
  GridCell (*cell)(uint32_t column, uint32_t row);
};
inline constexpr uint32_t kMenuGridRows = 4;
inline constexpr float kMenuCellIcon = 21.0F;
// The top left of the detail, right of the rule.
inline constexpr float kMenuDetailLeft = 206.0F;
inline constexpr float kMenuDetailTop = 36.0F;

// The Items or Masks tab's cell, and how many columns it has.
uint32_t itemTabColumns(MenuTab tab);
GridCell itemTabCell(MenuTab tab, uint32_t column, uint32_t row);
// The Items tab's cell, none right of its five columns.
GridCell inventoryCell(uint32_t column, uint32_t row);
// The item in the inventory's slot.
uint8_t inventoryItem(uint8_t slot);

// The grid with its cursor, the item under it larger while it is `taken`; that item.
uint8_t drawItemGrid(MenuCanvas &canvas, const MenuGrid &grid, uint32_t cursorColumn,
                     uint32_t cursorRow, bool taken = false);

// The detail right of the rule: an item's icon large, its name, what is carried of it and its
// description; or the icon at `frame` with the game's item message `text` (menu_text.toml Item).
void drawItemDetail(MenuCanvas &canvas, uint8_t item);
void drawItemDetail(MenuCanvas &canvas, uint8_t frame, uint8_t text);
// The line under the detail's name: "label 20 / 30", without a capacity of 0.
void drawDetailCount(MenuCanvas &canvas, int32_t label, uint32_t count, uint32_t capacity);

// A click on a cell of the grid, taken.
bool clickGrid(const MenuGrid &grid, uint32_t &column, uint32_t &row);

// The tab's buttons and clicks before the screen's update: A takes the cursor's item and puts it
// back, as B does; a click on a cell puts the game's cursor there. The game's own item buttons stay
// out of it.
void updateItemMenu(uint8_t *play, MenuTab tab, uintptr_t screen);

// Whether an item is taken, waiting for the slot's button that assigns it (slot_items.cpp), and
// the end of that.
bool itemTaken();
void dropItem();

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

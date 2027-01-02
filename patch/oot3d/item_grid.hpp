// The item screen's grid above the tabs along the bottom and left of the slot column: where its
// nodes sit, and the game's cursor and stylus on it (item_grid.cpp).
#pragma once

#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The columns of the game's own screen's grid; ItemMenu's last column is its buttons', which the
// slot column replaces there. The single-screen menus show that column as four more cells: the
// game puts an item in it once the others are full, and a whole file has more than they hold
// (issue 0206).
inline constexpr int32_t kGridColumns = kItemMenuColumns - 1;

// A menu sound (SFX_MENU_*), played as the game's menus play theirs.
void playMenuSound(uint32_t sfx);
// The cursor put on the grid's node at (column, row), as the pad moves it (the single-screen
// menus' click on a cell).
void placeItemCursorAt(int32_t column, int32_t row);
// The node under the item screen's cursor: its column and row, which the game's cursor update
// steps (every reader of the cursor reads this, so all follow the one the game moves).
int32_t itemCursorNode();
// The item being moved assigned to a slot (the single-screen menus, slot_items.cpp): it goes back
// to its node and the move ends.
void finishItemAssign();
// The node an item is being moved from while one is, else -1.
int32_t itemMovedFrom();
// The layout of Link's age with every item that has a place on it once (issue 0206): the game's own
// clearing of the buttons' nodes puts an item on two nodes and leaves another without one.
void mendItemLayout();
// ItemMenu_NodePosition, overridden: node's place, its icon's top left.
void itemNodePosition(int node, float *x, float *y);
// ItemMenu_PlaceCursor, overridden: the cursor's corners aimed at its node.
void placeItemCursor();
// ItemMenu_UpdateCursor, overridden: the pad moves the cursor and picks, moves and assigns items.
void updateItemCursor();
// ItemMenu_UpdateTouch, overridden: the stylus does the same; `phase` 1 drops, 2 drags. Not 0
// while it took the touch.
int updateItemTouch(int phase);

} // namespace z3dmods::oot3d

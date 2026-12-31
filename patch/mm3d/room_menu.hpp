// The pages of the N64 game's pause menu (docs/plans/0155-n64-style-menus.md), drawn with the
// menus' canvas on the walls of a room (menu_room.hpp): Select Item, Map, Quest Status and Masks,
// each part where the N64 game has it, from the 3DS game's own icons and state. The turns, the
// prompts and the slots are pause_menu.cpp's.
#pragma once

#include "menu_canvas.hpp"
#include "menu_room.hpp"
#include "pause_menu.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::mm3d {

// One tick of the cursor, whose four rings go round.
void stepRoomCursor();
// Page `page` from its own top left, on the wall the canvas stands on; the cursor where `lit`.
void drawRoomPage(MenuCanvas &canvas, RoomPage page, bool lit);
// How the game's map, in the top screen's pixels, lies on the map page, and its opening there.
ScreenScale roomMapPlacing();
RoomArea roomMapOpening();

// The stone plate before the room with the name of what page `page`'s cursor is on, if given.
void drawRoomPlate(MenuCanvas &canvas, const RoomPage *page);
// The plates a page is turned on, at the page's sides, and -1 or 1 for the one under a click at
// (x, y), the canvas's pixels, or 0.
void drawRoomPointers(MenuCanvas &canvas);
int roomPointerAt(float x, float y);
// A plate of the room's stone, for the day and the clock.
void drawRoomStone(MenuCanvas &canvas, const RoomArea &area);

// A click at (x, y) of page `page`'s own pixels: the buttons it presses.
uint32_t clickRoomPage(RoomPage page, float x, float y);
// The pad on Quest Status, before the Gear screen's and the songs' updates read it; whether it
// opens the notebook.
bool updateQuestPage(uint8_t *play);
// The prompts Quest Status adds, into `prompts`: how many.
size_t questPagePrompts(MenuPrompt *prompts);
// The item page `page`'s cursor is on, for the slots that hold it.
uint8_t roomItem(RoomPage page);

} // namespace z3dmods::mm3d

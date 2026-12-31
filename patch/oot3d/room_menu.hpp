// The pages of the N64 game's pause menu (docs/plans/0155-n64-style-menus.md), drawn with the
// menus' canvas on the walls of a room (menu_room.hpp): Select Item, Map, Quest Status and
// Equipment, each part where the N64 game has it, from the 3DS game's own icons and state. What
// the pages share, the turns, the prompts and the slots are pause_menu.cpp's.
#pragma once

#include "menu_canvas.hpp"
#include "menu_room.hpp"
#include "pause_menu.hpp"

#include <stddef.h>
#include <stdint.h>

namespace z3dmods::oot3d {

// Page `page` from its own top left, on the wall the canvas stands on; the cursor where `lit`.
void drawRoomPage(MenuCanvas &canvas, RoomPage page, bool lit);
// The map page's picture, over which its frame is drawn: how the game's map screen, in the touch
// screen's pixels, lies on the page.
ScreenScale roomMapPlacing(bool overworld);
// Behind a dungeon's map, before it is drawn: dark, and stone above and below its paper.
void drawRoomMapBack(MenuCanvas &canvas);

// The stone plate before the room with the name of what the cursor is on, a message (0 for none).
void drawRoomPlate(MenuCanvas &canvas, int32_t name);
int32_t roomName(RoomPage page);
// The plates a page is turned on, at the page's sides.
void drawRoomPointers(MenuCanvas &canvas);
// -1 or 1 for the plate under a click at (x, y), the canvas's pixels, or 0.
int roomPointerAt(float x, float y);

// The pad on the gear screen's page `page`; the buttons the game's own update is then given.
uint32_t updateRoomPage(RoomPage page, uint32_t pressed, uint32_t repeated);
// A click at (x, y) of page `page`'s own pixels: the buttons it presses.
uint32_t clickRoomPage(RoomPage page, float x, float y);
// The prompts the gear screen's page adds, into `prompts`: how many.
size_t roomPagePrompts(RoomPage page, MenuPrompt *prompts);
// The song under the Quest Status page's cursor, learned, or -1; the one taken for a slot, or -1.
int32_t roomSong();
int32_t roomSongTaken();
void dropRoomSong();
// The item the cursor is on, for the slots that hold it.
uint8_t roomItem(RoomPage page);

} // namespace z3dmods::oot3d

// What the pause menus' pages show, read from the game (decomp docs/pause.md): the gear screen's
// cells, the songs and the items' counts. The tabs (menu_tabs.cpp) and the room's pages
// (room_menu.cpp) draw the same things from it.
#pragma once

#include "symbols.hpp"

#include <stdint.h>

namespace z3dmods::oot3d {

// The gear screen's cells that A equips: a kind's three in a row.
inline constexpr int32_t kEquipCells = kGearMenuEquipKinds * 3;
// Four pieces make a heart.
inline constexpr uint32_t kPiecesPerHeart = 4;

// What the save holds of a gear cell (GEAR_MENU_CELL_*), 0 for nothing.
uint32_t cellOwned(int32_t cell);
// The item a gear cell shows: its level's for the upgrades, the ocarina owned for the ocarina's,
// none for one not owned.
uint8_t cellItem(int32_t cell);
// The same, and the heart pieces' cell names its piece while none is held, too.
uint8_t cellNamedItem(int32_t cell);
// The item whose message names and describes what the cell shows: cellNamedItem's, but the third
// sword's is Biggoron's Sword, the Giant's Knife or the broken one, as the game's own screen tells.
uint8_t cellWords(int32_t cell);
bool cellEquipped(int32_t cell);
// Equips what the cell holds, as the game does; whether the game's own icon set off for its button.
bool equipCell(int32_t cell);

// The ocarina alone, after the twelve songs of slot_items.cpp's numbering: the game's item screen
// has no place for it, so it is taken among its songs.
inline constexpr int32_t kSongOcarina = 12;
// Whether song `song` (slot_items.cpp's numbering, Minuet first) is learned, or the ocarina had.
bool songLearned(int32_t song);
// The slot that holds the learned song or the ocarina, or -1: a song is played from the menus
// through its slot.
int32_t songSlot(int32_t song);

// The items with a count: each one's words, and its upgrade where the game has its capacity.
struct Ammo {
  uint8_t item;
  int32_t message;
  int32_t upgrade;
};
// The entry of `item`, held in inventory slot `slot`; null for one without a count.
const Ammo *ammoOf(uint8_t item, uint8_t slot);
uint32_t ammoCount(uint8_t slot);
// The most the item's upgrade holds, 0 where the game has none.
uint32_t ammoCapacity(const Ammo &ammo);

// The pad's direction in `repeated`, one of the four buttons, or 0.
uint32_t padDirection(uint32_t repeated);

} // namespace z3dmods::oot3d

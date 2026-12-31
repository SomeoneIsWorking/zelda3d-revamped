// The single-screen Gear tab, drawn over the game's Gear screen, whose cells it reads: what the
// player carries that no button takes, and the picture in the Pictograph Box.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Takes this frame's buttons and click before the Gear screen's update reads them: the D-pad moves
// the cursor and the game gets A on the Pictograph Box alone; B, L and R are left.
void updateGearMenu(uint8_t *play);

// A cell of the game's Gear screen (GEAR_CELL_*): whether it holds anything, its icon's frame in
// the item icons' picture and its item message, from the first (menu_text.toml Item).
bool gearCellHeld(uint8_t cell);
uint8_t gearCellFrame(uint8_t cell);
uint8_t gearCellText(uint8_t cell);
// The pieces of heart held, 0 to 3.
uint32_t heartPieces();
// Whether the save holds a picture to look at, and whether it is shown.
bool pictureHeld();
bool pictureShown();

// GearScreen_Draw's page, with the tab in its place (gear_screen.cpp).
void drawGearMenu(void *manager);

} // namespace z3dmods::mm3d

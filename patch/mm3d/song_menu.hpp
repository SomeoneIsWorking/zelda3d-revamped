// The Songs tab (docs/plans/single-screen-menu-mockups.md), drawn over the Gear screen with the
// single-screen menus: the ocarina's twelve songs, the cursor's on a staff with where it was
// learned and what it does, and the slots.
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Whether the Songs tab is up.
bool songMenuUp();

// The cursor's song list entry, once learned; else -1.
int32_t songMenuEntry();

// Takes this frame's buttons before the Gear screen's update reads them: up and down move the
// cursor, A plays its song in play; B, L and R are left (pause_menu.cpp).
void updateSongMenu(uint8_t *play);

// GearScreen_Draw's page, with the tab in its place (gear_screen.cpp).
void drawSongMenu(void *manager);

} // namespace z3dmods::mm3d

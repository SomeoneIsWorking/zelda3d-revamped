// What runs once per play frame before the game's own update (play_update.cpp).
#pragma once

#include <stdint.h>

namespace z3dmods::mm3d {

// Plain play: no cutscene, scene change or text box, the HUD up.
bool inPlainPlay(void *play);

void updateSlotItems(void *play);
// Plays a learned song list entry on the ocarina once play is back (slot_items.cpp).
void playSongFromMenu(uint32_t entry);
void updateAutosave(void *play);
void updateNotebook(void *play);
// The game's options held at the player's (common_options.cpp).
void holdCommonOptions();
// The mouse's turn the camera did not take is dropped (mouse_camera.cpp).
void dropUntakenLook();

} // namespace z3dmods::mm3d

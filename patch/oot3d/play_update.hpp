// Play_Update and Gameplay_Destroy overridden (play_update.cpp): what runs once per play frame
// before the game's own, and what a play state's end releases.
#pragma once

namespace z3dmods::oot3d {

void updateSlotItems(void *play);
void updateAutosave(void *play);
void updateLawnGrass(void *play);
void leaveLawnGrass();
// After a tick: whether a chest skip runs another in this frame.
bool chestSkipTick(void *play);
// Inside the game's Play_Update.
bool playUpdating();

} // namespace z3dmods::oot3d

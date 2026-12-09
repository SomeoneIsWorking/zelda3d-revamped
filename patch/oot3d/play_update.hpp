// Play_Update and Gameplay_Destroy overridden (play_update.cpp): what runs once per play frame
// before the game's own, and what a play state's end releases.
#pragma once

namespace z3dmods::oot3d {

void updateSlotItems(void *play);
// The Debug menu's requests: first, so a warp asks before the game's update (debug_tools.cpp).
void updateDebugTools(void *play);
void leaveDebugTools();
void updateAutosave(void *play);
void updateActorReach(void *play);
void updateLawnGrass(void *play);
void leaveLawnGrass();
void updateVineWalls(void *play);
void leaveVineWalls();
// After the actors and the lawn: the vines' marker (vine_walls.cpp).
void drawVineWalls(void *play);
// The install's scenes table's byte for the play state's scene (vine_walls.cpp): its relief marker
// in the low bits, kSceneHasIvy and kSceneHasStems.
unsigned char vineScene(void *play);
inline constexpr unsigned char kSceneHasIvy = 0x10;
inline constexpr unsigned char kSceneHasStems = 0x20;
// After a tick: whether the scene skip runs another in this frame.
bool sceneSkipTick(void *play);
// Between two of the scene skip's ticks: the camera update the frame's draw would have run.
void sceneSkipCamera(void *play);
// Inside the game's Play_Update.
bool playUpdating();

} // namespace z3dmods::oot3d

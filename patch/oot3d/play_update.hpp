// Play_Update and Gameplay_Destroy overridden (play_update.cpp): what runs once per play frame
// before the game's own, and what a play state's end releases.
#pragma once

namespace z3dmods::oot3d {

// Whether a text box is up.
bool textUp();

void updateSlotItems(void *play);
// The Debug menu's requests: first, so a warp asks before the game's update (debug_tools.cpp).
void updateDebugTools(void *play);
void leaveDebugTools();
void updateAutosave(void *play);
// A save through the game's own routine now (autosave.cpp): false when refused (a write queued,
// out of normal play, the debug file); whether a write is still queued.
bool saveNow(void *play);
bool saveWriting();
// The single-screen menus' Save (pause_menu.cpp): START, or a click on its prompt, saves while
// they are up.
void updateMenuSave(void *play);
void updateActorReach(void *play);
void updateLawnGrass(void *play);
void leaveLawnGrass();
// The climbing vines' choice to the link block (vine_walls.cpp).
void updateVineWalls();
// The install's scenes table's byte for the play state's scene (vine_walls.cpp): kSceneHasIvy,
// kSceneHasStems and kSceneHasLawn.
unsigned char vineScene(void *play);
inline constexpr unsigned char kSceneHasIvy = 0x10;
inline constexpr unsigned char kSceneHasStems = 0x20;
inline constexpr unsigned char kSceneHasLawn = 0x40;
// The cutscene skip's press let go once no script has run for a while (cutscene_skip.cpp).
void updateCutsceneSkip();
// After a tick: whether the cutscene skip runs another in this frame.
bool cutsceneSkipTick();
// The scene skip's press goes on through a script it read its way to.
void joinCutsceneSkip();
// After a tick: whether the scene skip runs another in this frame.
bool sceneSkipTick(void *play, bool scriptSkipped);
// Whether Start skips what is on: a script, or a scene the game holds Link in.
bool sceneSkippable(void *play);
// Whether that tick stopped reading texts at a script.
bool sceneSkipReachedScript();
// Between two of a skip's ticks: the camera update the frame's draw would have run
// (scene_skip.cpp).
void betweenTicks(void *play);
// Inside the game's Play_Update.
bool playUpdating();

} // namespace z3dmods::oot3d

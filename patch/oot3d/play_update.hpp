// Play_Update and Gameplay_Destroy overridden (play_update.cpp): what runs once per play frame
// before the game's own, and what a play state's end releases.
#pragma once

#include <stdint.h>

namespace z3dmods::oot3d {

// Whether a text box is up.
bool textUp();

void updateSlotItems(void *play);
// A text's answer the player tapped, given (text_answer.cpp).
void answerText(void *play);
// On touch the box leaves out the answers, which the app has as buttons (text_answer.cpp).
void hideAnswers();
// A letter about to be laid out by a text's renderer, where the pen is (text_answer.cpp).
void noteLetter(const void *renderer, uint32_t character);
// The buttons in a saved file as the game has them (slot_items.cpp).
void beforeSave();
// The Debug menu's requests: first, so a warp asks before the game's update (debug_tools.cpp).
void updateDebugTools(void *play);
// The play kept over a boot of the game (kept_play.cpp): where its file goes through said each
// update, and what a return owes once Link is `ready`; what the app asks for as an option that the
// game reads as it boots changes, to keep this play and, from the next boot's title, to go back.
void updateKeptPlay(void *play, bool ready);
void keepPlay(void *play);
void returnToPlay(void *play);
// The file in a slot's copy loaded and started, from the title (debug_tools.cpp).
void startSlot(void *play, int32_t file);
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
// Around the game's update: the way to the next area shortened, with the option (area_change.cpp).
void beforeAreaChange(void *play);
void afterAreaChange(void *play);
// Inside the game's Play_Update.
bool playUpdating();

} // namespace z3dmods::oot3d
